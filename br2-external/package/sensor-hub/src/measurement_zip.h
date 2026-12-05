#ifndef SENSOR_HUB_MEASUREMENT_ZIP_H
#define SENSOR_HUB_MEASUREMENT_ZIP_H

#include "measurement_csv.h"

struct archive;

struct archive *open_measurement_zip(FILE *output);
bool write_measurement_zip(struct archive *zip,
                           const struct csv_file files[CSV_ARCHIVE_COUNT + 1]);

#endif
