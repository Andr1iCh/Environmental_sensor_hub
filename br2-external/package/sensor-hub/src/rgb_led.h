#ifndef SENSOR_HUB_RGB_LED_H
#define SENSOR_HUB_RGB_LED_H

#define RGB_CHANNEL_COUNT 3

enum rgb_led_color {
	RGB_LED_OFF,
	RGB_LED_YELLOW,
	RGB_LED_GREEN,
	RGB_LED_BLUE,
	RGB_LED_RED
};

struct rgb_led {
	int brightness_fds[RGB_CHANNEL_COUNT];
	int lock_fd;
};

int rgb_led_open(struct rgb_led *led);
int rgb_led_set(struct rgb_led *led, enum rgb_led_color color);
void rgb_led_close(struct rgb_led *led);

#endif
