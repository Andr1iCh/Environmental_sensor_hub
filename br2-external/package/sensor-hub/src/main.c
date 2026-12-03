#include "bh1750.h"
#include "bme280.h"
#include "button.h"
#include "ds18b20.h"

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
#include <sys/signalfd.h>
#include <sys/timerfd.h>
#include <syslog.h>

#define DEFAULT_CSV "/var/lib/sensor-hub-measurements.csv"
#define CSV_HEADER "timestamp_utc,illuminance_lux,temperature,pressure_hpa,humidity_pct\n"
#define SAMPLE_INTERVAL_SECONDS 10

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

static int append_csv(const char *path, double lux, double temperature_celsius,
		      double pressure_hectopascals, double humidity_percent)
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
	if (flock(fd, LOCK_EX) < 0) {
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

enum { STOP_EVENT, TIMER_EVENT, BUTTON_EVENT, EVENT_COUNT };

static int run_sampling_loop(const char *csv, struct button *button,
			     struct pollfd events[EVENT_COUNT])
{
	const short event_error_flags = POLLERR | POLLHUP | POLLNVAL;
	uint64_t expirations;
	ssize_t timer_bytes_read;
	bool sample_now;
	int press;

	measure_and_log(csv, true);

	for (;;) {
		if (poll(events, EVENT_COUNT, -1) < 0) {
			if (errno == EINTR) {
				continue;
			}

			report_measurement_error("poll", true);
			return 1;
		}

		if (events[STOP_EVENT].revents & POLLIN) {
			return 0;
		}

		for (int event_index = 0; event_index < EVENT_COUNT; event_index++) {
			if (events[event_index].revents & event_error_flags) {
				syslog(LOG_ERR, "Unexpected error on a service event descriptor");
				return 1;
			}
		}

		sample_now = false;

		if (events[TIMER_EVENT].revents & POLLIN) {
			// reading the counter clears all pending timer ticks
			timer_bytes_read = read(events[TIMER_EVENT].fd, &expirations,
						sizeof(expirations));
			if (timer_bytes_read < 0) {
				report_measurement_error("timerfd read", true);
				return 1;
			}

			sample_now = true;
		}

		if (events[BUTTON_EVENT].revents & POLLIN) {
			press = button_read_press(button);
			if (press < 0) {
				report_measurement_error("GPIO23 button read", true);
				return 1;
			}

			if (press > 0) {
				sample_now = true;
			}
		}

		if (sample_now) {
			measure_and_log(csv, true);
		}
	}
}

static int run_service(const char *csv)
{
	const struct itimerspec schedule = {.it_interval = {.tv_sec = SAMPLE_INTERVAL_SECONDS},
					    .it_value = {.tv_sec = SAMPLE_INTERVAL_SECONDS}};
	struct pollfd events[EVENT_COUNT] = {[STOP_EVENT] = {.fd = -1, .events = POLLIN},
					     [TIMER_EVENT] = {.fd = -1, .events = POLLIN},
					     [BUTTON_EVENT] = {.fd = -1, .events = POLLIN}};
	struct button button = {0};
	sigset_t stop_signals;
	int result;

	openlog("sensor-hub", LOG_PID, LOG_DAEMON);

	// Block stop signals so poll() can receive them through signalfd.
	sigemptyset(&stop_signals);
	sigaddset(&stop_signals, SIGTERM);
	sigaddset(&stop_signals, SIGINT);

	if (sigprocmask(SIG_BLOCK, &stop_signals, NULL) < 0) {
		report_measurement_error("sigprocmask", true);
		return 1;
	}

	events[STOP_EVENT].fd = signalfd(-1, &stop_signals, SFD_CLOEXEC);
	if (events[STOP_EVENT].fd < 0) {
		report_measurement_error("signalfd", true);
		return 1;
	}

	result = 1;
	events[TIMER_EVENT].fd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC);
	if (events[TIMER_EVENT].fd < 0) {
		report_measurement_error("timerfd_create", true);
		goto close_stop;
	}

	if (timerfd_settime(events[TIMER_EVENT].fd, 0, &schedule, NULL) < 0) {
		report_measurement_error("timerfd_settime", true);
		goto close_timer;
	}

	events[BUTTON_EVENT].fd = button_open(&button);
	if (events[BUTTON_EVENT].fd < 0) {
		report_measurement_error("GPIO23 button unavailable", true);
	}

	result = run_sampling_loop(csv, &button, events);

	if (events[BUTTON_EVENT].fd >= 0) {
		button_close(&button);
	}

close_timer:
	close(events[TIMER_EVENT].fd);
close_stop:
	close(events[STOP_EVENT].fd);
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
		return measure_and_log(csv, false);
	}

	return run_service(csv);
}
