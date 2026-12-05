#include "bh1750.h"
#include "bme280.h"
#include "button.h"
#include "ds18b20.h"
#include "measurement_csv.h"
#include "ntp_status.h"
#include "rgb_led.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/inotify.h>
#include <sys/signalfd.h>
#include <sys/timerfd.h>
#include <syslog.h>

#define CSV_MAX_BYTES (8 * 1024 * 1024)
#define CSV_ROTATED 1
#define CSV_LOCK_RETRIES 10
#define CSV_LOCK_RETRY_NS 5000000L

#define SAMPLE_INTERVAL_SECONDS 10
#define NTP_WAIT_SECONDS 60
#define BLUE_PULSE_NS 300000000L
#define NTP_BLINK_PHASE_NS 500000000L

static int close_file_with_error(int fd)
{
	int error;

	// preserve the original error across close()
	error = errno;

	close(fd);

	errno = error;

	return -1;
}

static int check_csv_header(int fd)
{
	char header[sizeof(CSV_HEADER) - 1];
	ssize_t bytes_read;

	bytes_read = pread(fd, header, sizeof(header), 0);
	if (bytes_read < 0) {
		return -1;
	}

	if ((size_t)bytes_read != sizeof(header) ||
	    memcmp(header, CSV_HEADER, sizeof(header)) != 0) {
		errno = EINVAL;
		return -1;
	}

	return 0;
}

static int rotate_csv(void)
{
	char source[CSV_PATH_SIZE];
	char destination[CSV_PATH_SIZE];

	// move the oldest archives first so newer ones are not overwritten
	for (int archive = CSV_ARCHIVE_COUNT; archive > 1; archive--) {
		csv_archive_path(archive - 1, source);
		csv_archive_path(archive, destination);
		if (rename(source, destination) == 0) {
			csv_move_archive_index(source, destination);
		} else if (errno != ENOENT) {
			return -1;
		}
	}

	return rename(DEFAULT_CSV, DEFAULT_CSV ".1");
}

static int append_csv_record(const char *path, double lux, double temperature_celsius,
			     double pressure_hectopascals, double humidity_percent, bool rotate)
{
	struct stat info;
	struct tm utc;

	char timestamp[32];
	char record[400];

	const char *header;

	time_t now;
	ssize_t written;
	size_t timestamp_length;

	int fd;
	int length;

	now = time(NULL);

	if (now == (time_t)-1) {
		return -1;
	}

	if (gmtime_r(&now, &utc) == NULL) {
		return -1;
	}

	timestamp_length = strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%SZ", &utc);

	if (timestamp_length == 0) {
		errno = EOVERFLOW;
		return -1;
	}

	fd = open(path, O_RDWR | O_CREAT | O_APPEND | O_NONBLOCK | O_CLOEXEC, 0644);

	if (fd < 0) {
		return -1;
	}

	// keep the header check and append under the same lock
	if (!rotate && flock(fd, LOCK_EX | LOCK_NB) < 0) {
		return close_file_with_error(fd);
	}

	if (fstat(fd, &info) < 0) {
		return close_file_with_error(fd);
	}

	if (S_ISREG(info.st_mode) == 0) {
		errno = EINVAL;
		return close_file_with_error(fd);
	}

	if (info.st_size == 0) {
		header = CSV_HEADER;
	} else {
		if (check_csv_header(fd) < 0) {
			if (errno == EINVAL) {
				fprintf(stderr, "%s has a different CSV header; use a new file.\n",
					path);
			}
			return close_file_with_error(fd);
		}
		header = "";
	}

	length = snprintf(record, sizeof(record), "%s%s,%.3f,%.3f,%.3f,%.3f\n", header, timestamp,
			  lux, temperature_celsius, pressure_hectopascals, humidity_percent);

	if (length < 0 || (size_t)length >= sizeof(record)) {
		errno = EOVERFLOW;
		return close_file_with_error(fd);
	}

	if (rotate && info.st_size > CSV_MAX_BYTES - length) {
		if (close(fd) < 0 || rotate_csv() < 0) {
			return -1;
		}

		return CSV_ROTATED;
	}

	written = write(fd, record, length);

	if (written == length) {
		return close(fd);
	}

	// restore the original file size after a short write
	if (written >= 0) {
		if (ftruncate(fd, info.st_size) < 0) {
			return close_file_with_error(fd);
		}

		errno = EIO;
	}

	return close_file_with_error(fd);
}

static int lock_csv_for_append(int fd)
{
	const struct timespec delay = {.tv_nsec = CSV_LOCK_RETRY_NS};
	int retries = CSV_LOCK_RETRIES;

	// give a history request time to finish opening its snapshot
	while (flock(fd, LOCK_EX | LOCK_NB) < 0) {
		if (errno != EWOULDBLOCK || retries == 0) {
			return -1;
		}

		if (nanosleep(&delay, NULL) < 0) {
			return -1;
		}

		retries--;
	}

	return 0;
}

static int append_csv(const char *path, double lux, double temperature_celsius,
		      double pressure_hectopascals, double humidity_percent)
{
	static int next_archive = 1;
	int lock_fd;
	int result;
	bool rotated = false;

	if (strcmp(path, DEFAULT_CSV) != 0) {
		return append_csv_record(path, lux, temperature_celsius, pressure_hectopascals,
					 humidity_percent, false);
	}

	// keep a stable lock while rotation replaces the active CSV file
	lock_fd = open(CSV_LOCK_PATH, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
	if (lock_fd < 0) {
		return -1;
	}

	if (lock_csv_for_append(lock_fd) < 0) {
		return close_file_with_error(lock_fd);
	}

	do {
		result = append_csv_record(path, lux, temperature_celsius, pressure_hectopascals,
					   humidity_percent, true);
		if (result == CSV_ROTATED) {
			rotated = true;
		}
	} while (result == CSV_ROTATED);

	if (result < 0) {
		return close_file_with_error(lock_fd);
	}

	if (close(lock_fd) < 0) {
		return -1;
	}

	// index outside the rotation lock, one existing archive per successful append
	if (rotated) {
		csv_index_archive(1);
	} else if (next_archive <= CSV_ARCHIVE_COUNT) {
		csv_index_archive(next_archive);
		next_archive++;
	}
	return 0;
}

static void report_measurement_error(const char *source, bool service_mode)
{
	int error;

	error = errno;

	if (service_mode) {
		syslog(LOG_ERR, "%s: %s", source, strerror(error));
	} else {
		perror(source);
	}
}

static int measure_and_log(const char *csv, bool service_mode)
{
	struct bme280_measurement bme280;
	double lux;
	double temperature_celsius;
	double ds18b20_temperature_celsius;

	if (bh1750_read_illuminance(&lux) < 0) {
		report_measurement_error("BH1750", service_mode);
		return 1;
	}

	if (bme280_read_measurement(&bme280) < 0) {
		report_measurement_error("BME280", service_mode);
		return 1;
	}

	if (ds18b20_read_temperature(&ds18b20_temperature_celsius) < 0) {
		report_measurement_error("DS18B20", service_mode);
		return 1;
	}

	temperature_celsius = (bme280.temperature_celsius + ds18b20_temperature_celsius) / 2.0;

	if (append_csv(csv, lux, temperature_celsius, bme280.pressure_hectopascals,
		       bme280.humidity_percent) < 0) {
		report_measurement_error(csv, service_mode);
		return 1;
	}

	if (!service_mode) {
		printf("%.3f lx, %.3f C, %.3f hPa, %.3f %% RH -> %s\n", lux, temperature_celsius,
		       bme280.pressure_hectopascals, bme280.humidity_percent, csv);
	}

	return 0;
}

enum {
	STOP_EVENT,
	SAMPLE_TIMER,
	BUTTON_EVENT,
	NTP_EVENT,
	LED_TIMER,
	NTP_BLINK_TIMER,
	EVENT_COUNT
};

struct service {
	struct pollfd events[EVENT_COUNT];
	struct button button;
	struct rgb_led led;
};

static int arm_timer(int fd, time_t seconds, long nanoseconds, time_t interval)
{
	const struct itimerspec schedule = {
		.it_interval = {.tv_sec = interval},
		.it_value = {.tv_sec = seconds, .tv_nsec = nanoseconds}
	};

	if (timerfd_settime(fd, 0, &schedule, NULL) < 0) {
		report_measurement_error("timerfd_settime", true);
		return -1;
	}

	return 0;
}

static int consume_timer(int fd)
{
	uint64_t expirations;

	// reading the timer counter clears all pending expirations
	if (read(fd, &expirations, sizeof(expirations)) < 0) {
		report_measurement_error("timerfd read", true);
		return -1;
	}

	return 0;
}

static int set_service_color(struct rgb_led *led, enum rgb_led_color color)
{
	if (rgb_led_set(led, color) < 0) {
		report_measurement_error("RGB output", true);
		return -1;
	}

	return 0;
}

static int check_ntp(struct pollfd *event)
{
	char notifications[4096];

	if (event->fd < 0) {
		return 0;
	}

	if (event->revents & POLLIN) {
		if (read(event->fd, notifications, sizeof(notifications)) < 0 &&
		    errno != EAGAIN && errno != EINTR) {
			report_measurement_error("NTP marker notifications", true);
			return -1;
		}
	}

	// directory events wake the loop but the marker confirms readiness
	if (access(NTP_READY_FILE, F_OK) == 0) {
		// poll ignores negative descriptors once the watch is closed
		close(event->fd);
		event->fd = -1;
		return 1;
	}

	return 0;
}

static int run_sampling_loop(const char *csv, struct service *service)
{
	const struct itimerspec blink = {
		.it_interval = {.tv_nsec = NTP_BLINK_PHASE_NS},
		.it_value = {.tv_nsec = NTP_BLINK_PHASE_NS}
	};
	struct pollfd *events = service->events;
	enum rgb_led_color idle_color = RGB_LED_YELLOW;
	bool sampling_started = false;
	bool sample_pending = false;
	bool blue_active = false;
	bool measurement_failed = false;
	bool sample_timer_elapsed;
	bool refresh_color = true;
	int poll_timeout = 0;
	int ntp_ready;
	int timeout_fd;
	int press;

	if (arm_timer(events[SAMPLE_TIMER].fd, NTP_WAIT_SECONDS, 0, 0) < 0) {
		return 1;
	}

	if (timerfd_settime(events[NTP_BLINK_TIMER].fd, 0, &blink, NULL) < 0) {
		report_measurement_error("NTP blink timer", true);
		return 1;
	}

	// the first poll does not block so an existing NTP marker is seen immediately
	for (;;) {
		if (poll(events, EVENT_COUNT, poll_timeout) < 0) {
			if (errno == EINTR) {
				continue;
			}

			report_measurement_error("poll", true);
			return 1;
		}
		poll_timeout = -1;

		if (events[STOP_EVENT].revents & POLLIN) {
			return 0;
		}

		for (int index = 0; index < EVENT_COUNT; index++) {
			if (events[index].revents & (POLLERR | POLLHUP | POLLNVAL)) {
				syslog(LOG_ERR, "Unexpected error on a service event descriptor");
				return 1;
			}
		}

		sample_timer_elapsed = (events[SAMPLE_TIMER].revents & POLLIN) != 0;
		if (sample_timer_elapsed && consume_timer(events[SAMPLE_TIMER].fd) < 0) {
			return 1;
		}

		ntp_ready = check_ntp(&events[NTP_EVENT]);
		if (ntp_ready < 0) {
			return 1;
		}
		if (ntp_ready > 0) {
			close(events[NTP_BLINK_TIMER].fd);
			events[NTP_BLINK_TIMER].fd = -1;
			idle_color = RGB_LED_GREEN;
			refresh_color = true;
		} else if (events[NTP_BLINK_TIMER].revents & POLLIN) {
			if (consume_timer(events[NTP_BLINK_TIMER].fd) < 0) {
				return 1;
			}
			if (idle_color == RGB_LED_YELLOW) {
				idle_color = RGB_LED_OFF;
			} else {
				idle_color = RGB_LED_YELLOW;
			}
			refresh_color = true;
		}

		if (!sampling_started && (ntp_ready > 0 || sample_timer_elapsed)) {
			// reuse the startup timeout timer for periodic measurements
			if (arm_timer(events[SAMPLE_TIMER].fd, SAMPLE_INTERVAL_SECONDS, 0,
				      SAMPLE_INTERVAL_SECONDS) < 0) {
				return 1;
			}
			if (ntp_ready == 0) {
				syslog(LOG_WARNING, "NTP wait timed out; using current system time");

				timeout_fd = open(NTP_TIMEOUT_FILE, O_WRONLY | O_CREAT | O_CLOEXEC, 0644);
				if (timeout_fd < 0) {
					report_measurement_error("NTP timeout marker", true);
				} else {
					close(timeout_fd);
				}
			}

			sampling_started = true;
			sample_pending = true;
		} else if (sample_timer_elapsed) {
			sample_pending = true;
		}

		if (events[BUTTON_EVENT].revents & POLLIN) {
			press = button_read_press(&service->button);
			if (press < 0) {
				report_measurement_error("GPIO23 button read", true);
				return 1;
			}
			if (press > 0 && sampling_started) {
				sample_pending = true;
			}
		}

		if (events[LED_TIMER].revents & POLLIN) {
			if (consume_timer(events[LED_TIMER].fd) < 0) {
				return 1;
			}
			blue_active = false;
			refresh_color = true;
		}

		if (refresh_color && !blue_active && !measurement_failed) {
			if (set_service_color(&service->led, idle_color) < 0) {
				return 1;
			}
			refresh_color = false;
		}

		// defer pending measurements until the blue pulse finishes
		if (!sample_pending || blue_active) {
			continue;
		}

		sample_pending = false;
		// keep the RGB LED dark before reading the light sensor
		if (set_service_color(&service->led, RGB_LED_OFF) < 0) {
			return 1;
		}

		measurement_failed = measure_and_log(csv, true) != 0;
		if (measurement_failed) {
			if (set_service_color(&service->led, RGB_LED_RED) < 0) {
				return 1;
			}
			continue;
		}

		if (set_service_color(&service->led, RGB_LED_BLUE) < 0 ||
		    arm_timer(events[LED_TIMER].fd, 0, BLUE_PULSE_NS, 0) < 0) {
			return 1;
		}
		blue_active = true;
	}
}

static int open_service_events(struct service *service)
{
	struct pollfd *events = service->events;
	sigset_t stop_signals;

	// block stop signals so the event loop receives them through signalfd
	sigemptyset(&stop_signals);
	sigaddset(&stop_signals, SIGTERM);
	sigaddset(&stop_signals, SIGINT);

	if (sigprocmask(SIG_BLOCK, &stop_signals, NULL) < 0) {
		report_measurement_error("sigprocmask", true);
		return -1;
	}

	events[STOP_EVENT].fd = signalfd(-1, &stop_signals, SFD_CLOEXEC);
	if (events[STOP_EVENT].fd < 0) {
		report_measurement_error("signalfd", true);
		return -1;
	}

	events[SAMPLE_TIMER].fd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC);
	events[LED_TIMER].fd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC);
	events[NTP_BLINK_TIMER].fd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC);
	if (events[SAMPLE_TIMER].fd < 0 || events[LED_TIMER].fd < 0 ||
	    events[NTP_BLINK_TIMER].fd < 0) {
		report_measurement_error("timerfd_create", true);
		return -1;
	}

	events[NTP_EVENT].fd = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
	if (events[NTP_EVENT].fd < 0 ||
	    inotify_add_watch(events[NTP_EVENT].fd, "/run", IN_CREATE | IN_MOVED_TO) < 0) {
		report_measurement_error("watch /run for the NTP marker", true);
		return -1;
	}

	events[BUTTON_EVENT].fd = button_open(&service->button);
	if (events[BUTTON_EVENT].fd < 0) {
		report_measurement_error("GPIO23 button unavailable", true);
	}

	return 0;
}

static int run_service(const char *csv)
{
	struct service service = {0};
	int result = 1;

	openlog("sensor-hub", LOG_PID, LOG_DAEMON);

	for (int index = 0; index < EVENT_COUNT; index++) {
		service.events[index].fd = -1;
		service.events[index].events = POLLIN;
	}

	if (rgb_led_open(&service.led) < 0) {
		report_measurement_error("RGB initialization", true);
		return 1;
	}

	if (unlink(NTP_TIMEOUT_FILE) < 0 && errno != ENOENT) {
		report_measurement_error("remove previous NTP timeout marker", true);
	}

	if (open_service_events(&service) == 0) {
		result = run_sampling_loop(csv, &service);
	}

	if (unlink(NTP_TIMEOUT_FILE) < 0 && errno != ENOENT) {
		report_measurement_error("remove NTP timeout marker", true);
	}

	if (set_service_color(&service.led, RGB_LED_OFF) < 0) {
		result = 1;
	}
	rgb_led_close(&service.led);

	if (service.events[BUTTON_EVENT].fd >= 0) {
		button_close(&service.button);
		service.events[BUTTON_EVENT].fd = -1;
	}

	for (int index = 0; index < EVENT_COUNT; index++) {
		if (service.events[index].fd >= 0) {
			close(service.events[index].fd);
		}
	}

	return result;
}

static int run_once(const char *csv)
{
	struct rgb_led led;
	int result;

	// reserve the RGB outputs in the off state before reading in manual mode
	if (rgb_led_open(&led) < 0) {
		if (errno == EBUSY) {
			fprintf(stderr, "RGB indicator is in use; stop the sensor-hub service before using --once.\n");
		} else {
			report_measurement_error("RGB initialization", false);
		}
		return 1;
	}

	result = measure_and_log(csv, false);
	rgb_led_close(&led);
	return result;
}

int main(int argc, char **argv)
{
	const char *csv;

	if (argc < 2 || argc > 3 ||
	    (strcmp(argv[1], "--once") != 0 && strcmp(argv[1], "--run") != 0)) {
		fprintf(stderr, "Usage: %s {--once|--run} [CSV_PATH]\n", argv[0]);
		return 2;
	}

	csv = DEFAULT_CSV;
	if (argc == 3) {
		csv = argv[2];
	}

	if (strcmp(argv[1], "--once") == 0) {
		return run_once(csv);
	}

	return run_service(csv);
}
