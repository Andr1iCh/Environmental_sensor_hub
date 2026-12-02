#include "bh1750.h"
#include "bme280.h"
#include "ds18b20.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <signal.h>
#include <stdbool.h>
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

static int run_service(const char *csv)
{
	const struct timespec pause = {.tv_sec = SAMPLE_INTERVAL_SECONDS, .tv_nsec = 0};
	sigset_t stop_signals;

	openlog("sensor-hub", LOG_PID, LOG_DAEMON);

	// block SIGTERM and SIGINT so sigtimedwait() handles them between samples
	sigemptyset(&stop_signals);
	sigaddset(&stop_signals, SIGTERM);
	sigaddset(&stop_signals, SIGINT);

	if (sigprocmask(SIG_BLOCK, &stop_signals, NULL) < 0) {
		report_measurement_error("sigprocmask", true);
		return 1;
	}

	for (;;) {
		measure_and_log(csv, true);

		if (sigtimedwait(&stop_signals, NULL, &pause) >= 0) {
			return 0;
		}

		// EAGAIN means the sampling delay elapsed.
		if (errno != EAGAIN && errno != EINTR) {
			report_measurement_error("sigtimedwait", true);
			return 1;
		}
	}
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
