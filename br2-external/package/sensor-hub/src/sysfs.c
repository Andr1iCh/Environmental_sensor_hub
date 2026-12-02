#include "sysfs.h"

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int sysfs_read_attribute(const char *device, const char *attribute, char *buffer,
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

int sysfs_read_number(const char *device, const char *attribute, double *value)
{
	char buffer[64];
	char *end;
	int result;

	result = sysfs_read_attribute(device, attribute, buffer, sizeof(buffer));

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
