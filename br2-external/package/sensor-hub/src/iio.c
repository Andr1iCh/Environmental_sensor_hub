#include "iio.h"
#include "sysfs.h"

#include <errno.h>
#include <glob.h>
#include <stdio.h>
#include <string.h>

#define IIO_DEVICES "/sys/bus/iio/devices/iio:device*"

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

			result = sysfs_read_attribute(device, "name", name, sizeof(name));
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
