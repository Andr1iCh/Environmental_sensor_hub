#include "ds18b20.h"
#include "sysfs.h"

#include <errno.h>
#include <glob.h>

#define DS18B20_DEVICES "/sys/bus/w1/devices/28-*"

int ds18b20_read_temperature(double *temperature_celsius)
{
	glob_t devices = {0};
	double temperature_millidegrees;
	int result;
	int error;

	result = glob(DS18B20_DEVICES, 0, NULL, &devices);
	if (result == GLOB_NOMATCH || (result == 0 && devices.gl_pathc == 0)) {
		globfree(&devices);
		errno = ENODEV;
		return -1;
	}
	if (result != 0) {
		globfree(&devices);
		if (result == GLOB_NOSPACE) {
			errno = ENOMEM;
		} else {
			errno = EIO;
		}
		return -1;
	}

	result = sysfs_read_number(devices.gl_pathv[0], "temperature", &temperature_millidegrees);
	error = errno;
	globfree(&devices);
	if (result < 0) {
		errno = error;
		return -1;
	}

	*temperature_celsius = temperature_millidegrees / 1000.0;
	return 0;
}
