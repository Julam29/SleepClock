/*
    Humidifier module
*/

#ifndef _HUMIDIFIER_H_
#define _HUMIDIFIER_H_

#include <stdbool.h>

// Initialize humidifier's GPIO pin and set initial states to off
void humidifier_init(void);

// Turn humidifier on/off depending on the current state
void humidifier_set_state(bool on);

// Returns the state in which the humidifier is currently at
bool humidifier_is_on(void);

// Turn off humidifier, release GPIO pin, and reset initialization flag
void humidifier_cleanup(void);

#endif
