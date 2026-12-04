#ifndef SENSOR_HUB_MEASUREMENT_CSV_H
#define SENSOR_HUB_MEASUREMENT_CSV_H

#define DEFAULT_CSV "/data/sensor-hub/sensor-hub-measurements.csv"
#define CSV_HEADER "timestamp_utc,illuminance_lux,temperature,pressure_hpa,humidity_pct\n"
#define CSV_ARCHIVE_COUNT 7
#define CSV_LOCK_PATH "/run/lock/sensor-hub-csv.lock"

#endif
