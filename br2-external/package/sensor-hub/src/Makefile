CFLAGS ?= -O2

SOURCES := main.c iio.c bh1750.c bme280.c
HEADERS := iio.h bh1750.h bme280.h

sensor-hub: $(SOURCES) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=gnu11 -Wall -Wextra $(LDFLAGS) -o $@ $(SOURCES) $(LDLIBS)
