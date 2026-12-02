#include "bh1750.h"
#include "iio.h"
#include "sysfs.h"

#include <errno.h>
#include <limits.h>
#include <math.h>

int bh1750_read_illuminance(double *lux)
{
	char device_path[PATH_MAX];
	double raw;
	double scale;

	if (iio_find_device("bh1750", device_path, sizeof(device_path)) < 0) {
		return -1;
	}
	if (sysfs_read_number(device_path, "in_illuminance_raw", &raw) < 0) {
		return -1;
	}
	if (sysfs_read_number(device_path, "in_illuminance_scale", &scale) < 0) {
		return -1;
	}

	*lux = raw * scale;
	if (raw < 0 || scale <= 0 || isfinite(*lux) == 0) {
		errno = ERANGE;
		return -1;
	}

	return 0;
}
