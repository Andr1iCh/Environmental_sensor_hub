#ifndef SENSOR_HUB_MEASUREMENT_CSV_H
#define SENSOR_HUB_MEASUREMENT_CSV_H

#include <stdbool.h>
#include <stdio.h>
#include <sys/stat.h>

#define DEFAULT_CSV "/data/sensor-hub/sensor-hub-measurements.csv"
#define CSV_HEADER "timestamp_utc,illuminance_lux,temperature,pressure_hpa,humidity_pct\n"
#define CSV_ARCHIVE_COUNT 7
#define CSV_LOCK_PATH "/run/lock/sensor-hub-csv.lock"

#define CSV_PATH_SIZE (sizeof(DEFAULT_CSV) + 16)
#define CSV_ROW_SIZE 400
#define UTC_TIMESTAMP_LENGTH 20

struct csv_file {
	FILE *stream;
	struct stat info;
};

struct csv_reader {
	char *line;
	size_t capacity;
	off_t remaining;
};

void csv_archive_path(int archive, char path[CSV_PATH_SIZE]);
int csv_open_file(struct csv_file *file, const char *path);
bool csv_read_header(const struct csv_file *file, struct csv_reader *reader);
const char *csv_next_measurement(const struct csv_file *file, struct csv_reader *reader);

bool csv_archive_end(const char *path, const struct stat *info,
		     char timestamp[UTC_TIMESTAMP_LENGTH + 1]);
void csv_index_archive(int archive);
void csv_move_archive_index(const char *source, const char *destination);

#endif
