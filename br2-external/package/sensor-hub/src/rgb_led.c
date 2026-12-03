#include "rgb_led.h"

#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#define RGB_LOCK_PATH "/run/lock/sensor-hub-rgb.lock"

static const char *const brightness_paths[RGB_CHANNEL_COUNT] = {
	"/sys/class/leds/red:status/brightness",
	"/sys/class/leds/green:status/brightness",
	"/sys/class/leds/blue:status/brightness"
};

// each row uses red, green, blue order
static const char *const color_levels[][RGB_CHANNEL_COUNT] = {
	[RGB_LED_OFF] = {"0\n", "0\n", "0\n"},
	[RGB_LED_YELLOW] = {"1\n", "1\n", "0\n"},
	[RGB_LED_GREEN] = {"0\n", "1\n", "0\n"},
	[RGB_LED_BLUE] = {"0\n", "0\n", "1\n"},
	[RGB_LED_RED] = {"1\n", "0\n", "0\n"}
};

static int write_brightness(int fd, const char *value)
{
	const size_t length = sizeof("0\n") - 1;
	ssize_t written;

	// reuse the sysfs descriptor by starting each write at offset zero
	if (lseek(fd, 0, SEEK_SET) < 0) {
		return -1;
	}

	written = write(fd, value, length);
	if (written < 0) {
		return -1;
	}
	if ((size_t)written != length) {
		errno = EIO;
		return -1;
	}

	return 0;
}

int rgb_led_open(struct rgb_led *led)
{
	int error;

	for (int channel = 0; channel < RGB_CHANNEL_COUNT; channel++) {
		led->brightness_fds[channel] = -1;
	}

	led->lock_fd = open(RGB_LOCK_PATH, O_CREAT | O_RDWR | O_CLOEXEC, 0600);
	if (led->lock_fd < 0) {
		return -1;
	}

	// keep the service and manual measurements from sharing the indicator
	if (flock(led->lock_fd, LOCK_EX | LOCK_NB) < 0) {
		if (errno == EWOULDBLOCK) {
			errno = EBUSY;
		}
		goto close_led;
	}

	for (int channel = 0; channel < RGB_CHANNEL_COUNT; channel++) {
		led->brightness_fds[channel] = open(brightness_paths[channel],
						  O_WRONLY | O_CLOEXEC);
		if (led->brightness_fds[channel] < 0) {
			goto close_led;
		}
	}

	if (rgb_led_set(led, RGB_LED_OFF) < 0) {
		goto close_led;
	}

	return 0;

close_led:
	error = errno;
	rgb_led_close(led);
	errno = error;
	return -1;
}

int rgb_led_set(struct rgb_led *led, enum rgb_led_color color)
{
	int first_error = 0;

	// attempt every channel even if a write fails so the other channels can turn off
	for (int channel = 0; channel < RGB_CHANNEL_COUNT; channel++) {
		if (write_brightness(led->brightness_fds[channel], color_levels[color][channel]) < 0 &&
		    first_error == 0) {
			first_error = errno;
		}
	}

	if (first_error != 0) {
		errno = first_error;
		return -1;
	}

	return 0;
}

void rgb_led_close(struct rgb_led *led)
{
	for (int channel = 0; channel < RGB_CHANNEL_COUNT; channel++) {
		if (led->brightness_fds[channel] >= 0) {
			close(led->brightness_fds[channel]);
		}
	}

	close(led->lock_fd);
}
