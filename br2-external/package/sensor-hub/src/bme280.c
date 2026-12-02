#include "bme280.h"
#include "iio.h"
#include "sysfs.h"

#include <limits.h>

int bme280_read_measurement(struct bme280_measurement *measurement)
{
	char device_path[PATH_MAX];
	double temperature_millidegrees;
	double pressure_kilopascals;
	double humidity_millipercent;

	if (iio_find_device("bme280", device_path, sizeof(device_path)) < 0) {
		return -1;
	}
	if (sysfs_read_number(device_path, "in_temp_input", &temperature_millidegrees) < 0) {
		return -1;
	}

	if (sysfs_read_number(device_path, "in_pressure_input", &pressure_kilopascals) < 0) {
		return -1;
	}
	if (sysfs_read_number(device_path, "in_humidityrelative_input", &humidity_millipercent) < 0) {
		return -1;
	}

	measurement->temperature_celsius = temperature_millidegrees / 1000.0;
	measurement->pressure_hectopascals = pressure_kilopascals * 10.0;
	measurement->humidity_percent = humidity_millipercent / 1000.0;
	return 0;
}
