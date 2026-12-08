/*
    Entire alarm clock subsystem that controls user cmds along with storing .wav files
*/

#ifndef _ALARM_MANAGER_H_
#define _ALARM_MANAGER_H_

#include <stdbool.h>

typedef enum {
    STATE_IDLE = 0,
    STATE_SLEEPING_REWARD,
    STATE_BEDTIME_PUNISHMENT,
    STATE_ALARM_RINGING
} SystemState;

typedef enum {
    SOUND_BY_THE_SEASIDE,
    SOUND_EARLY_RISER,
    SOUND_LIVING_MICE,
    SOUND_RADAR,
    SOUND_ROOMMATES
} soundID;

// Initialize placeholders and the current state to idle. Set init flag to true
void alarm_manager_init(void);

// Check if an alarm should ring or whether bedtime conditions should be evaluated
// Also calls a helper function to deal with punishments or rewards (evaluate_bedtime(time_t now))
void alarm_manager_update(void);

// Stops the alarm and marks it as a handled process. Attempts to reschedule repeating alarms
void alarm_manager_dismiss(void);

// Stops the alarm and plays again depending on the argument given in minutes
void alarm_manager_snooze(int minutes);

// Configures hours, minutes, and the enable function on a manual alarm
void alarm_manager_set_manual_alarm(int hour, int minute, bool enabled);

// Retrieves current manual alarm configuration
void alarm_manager_get_manual_alarm(int *hour, int *minute, bool *enabled);

// Configure bedtime in hours and minutes
void alarm_manager_set_bedtime(int hour, int minute);

// Retrieve bedtime in hours and minutes
void alarm_manager_get_bedtime(int *hour, int *minute);

// Return system state
SystemState alarm_manager_get_state(void);

// Return Unix timestamp of the selected alarm
long long alarm_manager_get_active_alarm_timestamp(void);

// Stop audio playback and reset init flag
void alarm_manager_cleanup(void);

#endif
