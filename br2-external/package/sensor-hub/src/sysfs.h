#ifndef SENSOR_HUB_SYSFS_H
#define SENSOR_HUB_SYSFS_H

#include <stddef.h>

int sysfs_read_attribute(const char *device, const char *attribute, char *buffer,
			 size_t buffer_size);
int sysfs_read_number(const char *device, const char *attribute, double *value);

#endif
