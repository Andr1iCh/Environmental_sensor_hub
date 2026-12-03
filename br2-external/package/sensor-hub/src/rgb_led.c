#include "rgb_led.h"

#include <errno.h>
#include <stddef.h>

#define RGB_GPIO_CHIP "pinctrl-rp1"
#define RGB_RED_GPIO 17
#define RGB_GREEN_GPIO 27
#define RGB_BLUE_GPIO 22
#define RGB_CHANNEL_COUNT 3

// each row uses red, green, blue order with active-high outputs
static const int color_levels[][RGB_CHANNEL_COUNT] = {
	[RGB_LED_OFF] = {0, 0, 0},
	[RGB_LED_YELLOW] = {1, 1, 0},
	[RGB_LED_GREEN] = {0, 1, 0},
	[RGB_LED_BLUE] = {0, 0, 1},
	[RGB_LED_RED] = {1, 0, 0}
};

int rgb_led_open(struct rgb_led *led)
{
	unsigned int offsets[RGB_CHANNEL_COUNT] = {
		RGB_RED_GPIO, RGB_GREEN_GPIO, RGB_BLUE_GPIO
	};
	int error;

	led->chip = gpiod_chip_open_by_label(RGB_GPIO_CHIP);
	if (led->chip == NULL) {
		return -1;
	}

	// request all three outputs together with their initial level set to off
	if (gpiod_chip_get_lines(led->chip, offsets, RGB_CHANNEL_COUNT, &led->lines) < 0 ||
	    gpiod_line_request_bulk_output(&led->lines, "sensor-hub-rgb",
					  color_levels[RGB_LED_OFF]) < 0) {
		error = errno;
		gpiod_chip_close(led->chip);
		errno = error;
		return -1;
	}

	return 0;
}

int rgb_led_set(struct rgb_led *led, enum rgb_led_color color)
{
	return gpiod_line_set_value_bulk(&led->lines, color_levels[color]);
}

void rgb_led_close(struct rgb_led *led)
{
	gpiod_chip_close(led->chip);
}
