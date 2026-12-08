/*
    Streak system
    Success, punishments, incrementer
*/

#ifndef _STREAK_SYSTEM_H_
#define _STREAK_SYSTEM_H_

#include <stdbool.h>

// Initialize the streak to 0 and set the init flag to true
void streak_system_init(void);

// Retrieve the streak count
int streak_system_get_count(void);

// Increment the streak and save the streak by a helper function (save_streak())
// and keeping the punishment flag as false
void streak_system_record_success(void);

// Reset the streak counter and save it to the txt file
// along with setting the punshiment flag to true
void streak_system_record_failure(void);

// Returns the value of the punishment flag
bool streak_system_is_punished(void);

// Stop audio playback and set the punishment flag to false
void streak_system_clear_punishment(void);

// Save to the txt file before cleaning up and setting the init flag to false
void streak_system_cleanup(void);

#endif
