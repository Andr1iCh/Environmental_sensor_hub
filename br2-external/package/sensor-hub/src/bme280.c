#include "bme280.h"
#include "iio.h"
#include "sysfs.h"

#include <limits.h>

int bme280_read_temperature(double *temperature_celsius)
{
	char device_path[PATH_MAX];
	double temperature_millidegrees;

	if (iio_find_device("bme280", device_path, sizeof(device_path)) < 0) {
		return -1;
	}
	if (sysfs_read_number(device_path, "in_temp_input", &temperature_millidegrees) < 0) {
		return -1;
	}

	*temperature_celsius = temperature_millidegrees / 1000.0;
	return 0;
}
