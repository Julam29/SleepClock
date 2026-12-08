/*
    Detects whether the phone is plugged in from the BYAI
*/

#ifndef _PHONE_DETECTOR_H_
#define _PHONE_DETECTOR_H_

#include <stdbool.h>

// Open a GPIO pin for the phone and set initializer flag to true
void phone_detector_init(void);

// Returns the state of which a phone is plugged in or not
bool phone_detector_is_phone_present(void);

// Release access from GPIO pin and set initializer flag to false
void phone_detector_cleanup(void);

#endif
