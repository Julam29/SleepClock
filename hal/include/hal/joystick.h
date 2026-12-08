/*
    HAL module for initializing joystick setup and values
*/

#ifndef _JOYSTICK_H_
#define _JOYSTICK_H_

#include <stdbool.h>

typedef enum {
    JOYSTICK_NONE,
    JOYSTICK_CENTER,
    JOYSTICK_UP,
    JOYSTICK_DOWN,
    JOYSTICK_LEFT,
    JOYSTICK_RIGHT
} joystickDirection;

// Initialize joystick through SPI connection and GPIO initialization
void joystick_init(void);

// Close SPI communication and set init flag to false
void joystick_cleanup(void);

// Read the direction of joystick inputs and categorize them from the enum
joystickDirection get_direction(void);

// Retrieve the value of the joystick button in whatever state it currently is in
bool get_sel_press(void);

#endif
