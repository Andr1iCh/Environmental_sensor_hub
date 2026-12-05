CFLAGS ?= -O2

SOURCES := main.c sysfs.c iio.c bh1750.c bme280.c ds18b20.c button.c rgb_led.c measurement_csv.c
HEADERS := sysfs.h iio.h bh1750.h bme280.h ds18b20.h button.h rgb_led.h measurement_csv.h ntp_status.h
LDLIBS += -lgpiod

all: sensor-hub measurement-http

.PHONY: all

sensor-hub: $(SOURCES) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=gnu11 -Wall -Wextra $(LDFLAGS) -o $@ $(SOURCES) $(LDLIBS)

measurement-http: measurement_http.c measurement_csv.c measurement_csv.h measurement_zip.c measurement_zip.h ntp_status.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=gnu11 -Wall -Wextra $(LDFLAGS) -o $@ measurement_http.c measurement_csv.c measurement_zip.c -larchive
