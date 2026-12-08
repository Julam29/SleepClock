/*
    Manages calendar events, syncs with Google Calendar through a Python script, and
    manages physical alarms set on the SleepClock
*/

#ifndef _CALENDAR_SYNC_H_
#define _CALENDAR_SYNC_H_

#include <stdbool.h>

#define MAX_CACHED_EVENTS 250
#define MAX_SUMMARY_LEN   64

typedef enum {
    EVENT_TYPE_ALARM,
    EVENT_TYPE_GENERAL
} EventType;

typedef struct {
    long long timestamp;
    EventType type;
    char summary[MAX_SUMMARY_LEN];
} CalendarEvent;

// Initializes calendar module, cached events, and fetches Google Calendar events
void calendar_sync_init(void);

// Checks if 15 minutes has elapsed and will fetch new calendar events if so
void calendar_sync_update(void);

// Executes Python program and fetches events. Also updates last synchronization time
void calendar_sync_force_fetch(void);

// Reloads calendar events from local cache
void calendar_sync_reload(void);

// Clears cached events and resets initialization flag
void calendar_sync_cleanup(void);

// Creates a physical alarm set on the SleepClock and saves to cache
bool calendar_sync_add_physical_alarm(long long timestamp, const char *label);

// Removes the physical alarm
bool calendar_sync_remove_physical_alarm(long long timestamp);

// Reschedules a repeating alarm or removes one-time alarm
bool calendar_sync_reschedule_if_repeating(long long timestamp);

// Return number of cached events
int calendar_sync_get_count(void);

// Returns a pointer to the event at an array index
const CalendarEvent* calendar_sync_get_event_at(int index);

// Returns the next alarm and alarms that are a minute past
const CalendarEvent* calendar_sync_get_next_alarm(void);

// Returns first calendar event
const CalendarEvent* calendar_sync_get_next_general_event(void);

#endif
