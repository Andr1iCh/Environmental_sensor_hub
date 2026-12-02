#include "iio.h"

#include <errno.h>
#include <glob.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define IIO_DEVICES "/sys/bus/iio/devices/iio:device*"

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

int iio_read_number(const char *device, const char *attribute, double *value)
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

int iio_find_device(const char *sensor_name, char *device_path, size_t path_size)
{
	glob_t devices = {0};
	char name[64];
	int error = ENODEV;
	int result;
	int length;
	size_t index;

	result = glob(IIO_DEVICES, 0, NULL, &devices);

	if (result == GLOB_NOSPACE) {
		error = ENOMEM;
	} else if (result != 0 && result != GLOB_NOMATCH) {
		error = EIO;
	}

	if (result == 0) {
		for (index = 0; index < devices.gl_pathc; index++) {
			const char *device = devices.gl_pathv[index];

			result = read_attribute(device, "name", name, sizeof(name));
			if (result < 0) {
				continue;
			}
			if (strcmp(name, sensor_name) != 0) {
				continue;
			}

			length = snprintf(device_path, path_size, "%s", device);
			if (length < 0 || (size_t)length >= path_size) {
				error = ENAMETOOLONG;
			} else {
				error = 0;
			}
			break;
		}
	}

	globfree(&devices);

	if (error != 0) {
		errno = error;
		return -1;
	}

	return 0;
}
