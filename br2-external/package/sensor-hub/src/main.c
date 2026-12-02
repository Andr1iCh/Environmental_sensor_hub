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

#define DEFAULT_CSV "/var/lib/sensor-hub-samples.csv"
#define CSV_HEADER "timestamp_utc,illuminance_lux,bme280_temperature_c,ds18b20_temperature_c\n"

static int close_file_with_error(int fd)
{
	int error;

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

static int append_csv(const char *path, double lux, double bme280_temperature_celsius,
		      double ds18b20_temperature_celsius)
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

	length = snprintf(record, sizeof(record), "%s%s,%.3f,%.3f,%.3f\n", header, timestamp,
			  lux, bme280_temperature_celsius, ds18b20_temperature_celsius);

	if (length < 0 || (size_t)length >= sizeof(record)) {
		errno = EOVERFLOW;
		return close_file_with_error(fd);
	}

	written = write(fd, record, length);

	if (written == length) {
		return close(fd);
	}

	if (written >= 0) {
		if (ftruncate(fd, info.st_size) < 0) {
			return close_file_with_error(fd);
		}

		errno = EIO;
	}

	return close_file_with_error(fd);
}

int main(int argc, char **argv)
{
	const char *csv;
	double lux;
	double bme280_temperature_celsius;
	double ds18b20_temperature_celsius;
	int result;

	if (argc != 2 && argc != 3) {
		fprintf(stderr, "Usage: %s --once [CSV_PATH]\n", argv[0]);

		return 2;
	}

	if (strcmp(argv[1], "--once") != 0) {
		fprintf(stderr, "Usage: %s --once [CSV_PATH]\n", argv[0]);

		return 2;
	}

	if (argc == 3) {
		csv = argv[2];
	} else {
		csv = DEFAULT_CSV;
	}

	result = bh1750_read_illuminance(&lux);
	if (result < 0) {
		perror("BH1750");
		return 1;
	}

	result = bme280_read_temperature(&bme280_temperature_celsius);
	if (result < 0) {
		perror("BME280");
		return 1;
	}

	result = ds18b20_read_temperature(&ds18b20_temperature_celsius);
	if (result < 0) {
		perror("DS18B20");
		return 1;
	}

	result = append_csv(csv, lux, bme280_temperature_celsius, ds18b20_temperature_celsius);

	if (result < 0) {
		perror(csv);
		return 1;
	}

	printf("%.3f lx, BME280 %.3f C, DS18B20 %.3f C -> %s\n",
	       lux, bme280_temperature_celsius, ds18b20_temperature_celsius, csv);

	return 0;
}
