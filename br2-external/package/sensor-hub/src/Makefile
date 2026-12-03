CFLAGS ?= -O2

SOURCES := main.c sysfs.c iio.c bh1750.c bme280.c ds18b20.c button.c
HEADERS := sysfs.h iio.h bh1750.h bme280.h ds18b20.h button.h
LDLIBS += -lgpiod

sensor-hub: $(SOURCES) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=gnu11 -Wall -Wextra $(LDFLAGS) -o $@ $(SOURCES) $(LDLIBS)
