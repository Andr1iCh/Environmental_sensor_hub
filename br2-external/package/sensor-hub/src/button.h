#ifndef SENSOR_HUB_BUTTON_H
#define SENSOR_HUB_BUTTON_H

#include <stdbool.h>
#include <stdint.h>

struct gpiod_chip;
struct gpiod_line;

struct button {
	struct gpiod_chip *chip;
	struct gpiod_line *line;
	uint64_t last_edge_ms;
	bool has_last_edge;
};

int button_open(struct button *button);
int button_read_press(struct button *button);
void button_close(struct button *button);

#endif