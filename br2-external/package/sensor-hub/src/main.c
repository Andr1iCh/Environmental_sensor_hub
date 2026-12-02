#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define IIO_DEVICES "/sys/bus/iio/devices/iio:device*"
#define DEFAULT_CSV "/var/lib/sensor-hub.csv"
#define CSV_HEADER "timestamp_utc,illuminance_lux\n"

static int read_attribute(const char *device, const char *attribute, char *buffer,
			  size_t buffer_size)
{
	char path[PATH_MAX];
	FILE *file;
	int length;
	int error;

	length = snprintf(path, sizeof(path), "%s/%s", device, attribute);

	if (length < 0 || (size_t)length >= sizeof(path)) {
		errno = ENAMETOOLONG;
		return -1;
	}

	file = fopen(path, "r");

	if (file == NULL) {
		return -1;
	}

	if (fgets(buffer, buffer_size, file) == NULL) {
		if (ferror(file) != 0) {
			error = errno;
		} else {
			error = EIO;
		}

		fclose(file);
		errno = error;

		return -1;
	}

	if (fclose(file) == EOF) {
		return -1;
	}

	buffer[strcspn(buffer, "\n")] = '\0';

	return 0;
}

static int read_number(const char *device, const char *attribute, double *value)
{
	char buffer[64];
	char *end;
	int result;

	result = read_attribute(device, attribute, buffer, sizeof(buffer));

	if (result < 0) {
		return -1;
	}

	errno = 0;
	*value = strtod(buffer, &end);

	if (errno != 0) {
		errno = EINVAL;
		return -1;
	}

	if (end == buffer) {
		errno = EINVAL;
		return -1;
	}

	if (*end != '\0') {
		errno = EINVAL;
		return -1;
	}

	if (isfinite(*value) == 0) {
		errno = EINVAL;
		return -1;
	}

	return 0;
}

static int read_illuminance(double *lux)
{
	glob_t devices = {0};
	const char *device;
	char name[64];

	double raw;
	double scale;

	int error = ENODEV;
	int result;
	size_t i;

	result = glob(IIO_DEVICES, 0, NULL, &devices);

	if (result == GLOB_NOSPACE) {
		error = ENOMEM;
	} else if (result != 0 && result != GLOB_NOMATCH) {
		error = EIO;
	}

	if (result == 0) {
		for (i = 0; i < devices.gl_pathc; i++) {
			device = devices.gl_pathv[i];

			result = read_attribute(device, "name", name, sizeof(name));

			if (result < 0) {
				continue;
			}

			if (strcmp(name, "bh1750") != 0) {
				continue;
			}

			result = read_number(device, "in_illuminance_raw", &raw);

			if (result < 0) {
				error = errno;
				break;
			}

			result = read_number(device, "in_illuminance_scale", &scale);

			if (result < 0) {
				error = errno;
				break;
			}

			*lux = raw * scale;

			if (raw < 0 || scale <= 0 || isfinite(*lux) == 0) {
				error = ERANGE;
			} else {
				error = 0;
			}

			break;
		}
	}

	globfree(&devices);

	errno = error;

	if (error != 0) {
		return -1;
	}

	return 0;
}

static int close_file_with_error(int fd)
{
	int error;

	error = errno;

	close(fd);

	errno = error;

	return -1;
}

static int append_csv(const char *path, double lux)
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

	fd = open(path, O_WRONLY | O_CREAT | O_APPEND | O_NONBLOCK | O_CLOEXEC, 0644);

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
		header = "";
	}

	length = snprintf(record, sizeof(record), "%s%s,%.3f\n", header, timestamp, lux);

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
	double lux = 0.0;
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

	result = read_illuminance(&lux);

	if (result < 0) {
		perror("BH1750");
		return 1;
	}

	result = append_csv(csv, lux);

	if (result < 0) {
		perror(csv);
		return 1;
	}

	printf("%.3f lx -> %s\n", lux, csv);

	return 0;
}