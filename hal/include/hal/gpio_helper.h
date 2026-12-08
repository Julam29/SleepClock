/*
    Retrieves values from the GPIO pins on the BYAI
    Sets values to those GPIO pins as well
*/

#ifndef _GPIO_HELPER_H_
#define _GPIO_HELPER_H_

#include <stdbool.h>

typedef struct {
    int fd;
    bool is_output;
    bool is_valid;
} GpioHandle;

// Configure the GPIO as an output
GpioHandle gpio_open_output(const char *chip_path, unsigned int line_offset, int initial_val);

// Configure the GPIO as an input
GpioHandle gpio_open_input(const char *chip_path, unsigned int line_offset);

// Writes HIGH/LOW to the GPIO pin
void gpio_set_value(GpioHandle *handle, int value);

// Reads HIGH/LOW from the GPIO pin
int gpio_get_value(GpioHandle *handle);

// Releases access to that GPIO pin
void gpio_close(GpioHandle *handle);

#endif
