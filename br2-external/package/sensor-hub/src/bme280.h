#ifndef SENSOR_HUB_BME280_H
#define SENSOR_HUB_BME280_H

struct bme280_measurement {
	double temperature_celsius;
	double pressure_hectopascals;
	double humidity_percent;
};

int bme280_read_measurement(struct bme280_measurement *measurement);

#endif
