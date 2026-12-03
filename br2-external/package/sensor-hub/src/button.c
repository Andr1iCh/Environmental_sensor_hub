#include "button.h"

#include <errno.h>
#include <gpiod.h>
#include <stddef.h>

#define GPIO_CHIP_LABEL "pinctrl-rp1"
#define BUTTON_GPIO_OFFSET 23
#define BUTTON_DEBOUNCE_MS 50
#define BUTTON_PRESS_EDGE GPIOD_LINE_EVENT_FALLING_EDGE

static int close_chip_with_error(struct gpiod_chip *chip)
{
	int error;

	error = errno;
	gpiod_chip_close(chip);
	errno = error;
	return -1;
}

int button_open(struct button *button)
{
	struct gpiod_chip *chip;
	struct gpiod_line *line;
	int fd;

	chip = gpiod_chip_open_by_label(GPIO_CHIP_LABEL);
	if (chip == NULL) {
		return -1;
	}

	line = gpiod_chip_get_line(chip, BUTTON_GPIO_OFFSET);
	if (line == NULL) {
		return close_chip_with_error(chip);
	}

	if (gpiod_line_request_both_edges_events(line, "sensor-hub-button") < 0) {
		return close_chip_with_error(chip);
	}

	fd = gpiod_line_event_get_fd(line);
	if (fd < 0) {
		return close_chip_with_error(chip);
	}

	button->chip = chip;
	button->line = line;
	button->has_last_edge = false;
	return fd;
}

int button_read_press(struct button *button)
{
	struct gpiod_line_event event;
	uint64_t event_ms;
	uint64_t elapsed_ms;
	bool is_bounce;

	if (gpiod_line_event_read(button->line, &event) < 0) {
		return -1;
	}

	event_ms = (uint64_t)event.ts.tv_sec * 1000;
	event_ms += event.ts.tv_nsec / 1000000;

	is_bounce = false;

	if (button->has_last_edge) {
		elapsed_ms = event_ms - button->last_edge_ms;

		if (elapsed_ms < BUTTON_DEBOUNCE_MS) {
			is_bounce = true;
		}
	}

	button->last_edge_ms = event_ms;
	button->has_last_edge = true;

	if (is_bounce) {
		return 0;
	}

	if (event.event_type != BUTTON_PRESS_EDGE) {
		return 0;
	}

	return 1;
}

void button_close(struct button *button)
{
	gpiod_chip_close(button->chip);
}