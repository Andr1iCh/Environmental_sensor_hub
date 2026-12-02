#ifndef SENSOR_HUB_IIO_H
#define SENSOR_HUB_IIO_H

#include <stddef.h>

int iio_find_device(const char *sensor_name, char *device_path, size_t path_size);
int iio_read_number(const char *device, const char *attribute, double *value);

#endif
