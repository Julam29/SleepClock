#include "calendar_sync.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CACHE_FILE "calendar_cache.txt"
#define UPDATE_INTERVAL_MS (15 * 60 * 1000LL)
#define PYTHON_SCRIPT_CMD "python3 scripts/fetch_calendar.py > /dev/null 2>&1"
#define PHYSICAL_PREFIX "[Physical] "
#define ALARM_GRACE_SEC 60LL

static bool is_initialized = false;
static long long last_update_time = 0;

static CalendarEvent cached_events[MAX_CACHED_EVENTS];
static int cached_event_count = 0;

// Returns current Unix time
static long long get_time_in_ms(void) {
    struct timespec spec;
    clock_gettime(CLOCK_REALTIME, &spec);
    return ((long long)spec.tv_sec * 1000LL) + ((long long)spec.tv_nsec / 1000000LL);
}

// Compares timestamps of 2 different events
static int compare_events(const void *a, const void *b) {
    const CalendarEvent *ea = (const CalendarEvent *)a;
    const CalendarEvent *eb = (const CalendarEvent *)b;
    if (ea->timestamp < eb->timestamp) return -1;
    if (ea->timestamp > eb->timestamp) return 1;
    return 0;
}

// Sorts cached events with qsort()
static void sort_cached_events(void) {
    if (cached_event_count > 1) {
        qsort(cached_events, (size_t)cached_event_count, sizeof(CalendarEvent), compare_events);
    }
}

// Reads calendar events from txt file into array
static void load_cache_from_disk(void) {
    FILE *file = fopen(CACHE_FILE, "r");
    if (!file) return;

    cached_event_count = 0;
    char line[256];

    while (fgets(line, sizeof(line), file) && cached_event_count < MAX_CACHED_EVENTS) {
        line[strcspn(line, "\r\n")] = '\0';

        char *saveptr = NULL;
        char *token = strtok_r(line, "|", &saveptr);
        if (!token) continue;
        long long ts = atoll(token);

        char *type_str = strtok_r(NULL, "|", &saveptr);
        if (!type_str) continue;

        char *summary_str = strtok_r(NULL, "|", &saveptr);
        if (!summary_str) continue;

        CalendarEvent *ev = &cached_events[cached_event_count];
        ev->timestamp = ts;
        ev->type = (strcmp(type_str, "ALARM") == 0) ? EVENT_TYPE_ALARM : EVENT_TYPE_GENERAL;
        snprintf(ev->summary, sizeof(ev->summary), "%s", summary_str);

        cached_event_count++;
    }

    fclose(file);
}

// Write the events from the array into the txt file
static bool write_cache_to_disk(void) {
    FILE *file = fopen(CACHE_FILE, "w");
    if (!file) return false;

    for (int i = 0; i < cached_event_count; i++) {
        const char *type_str = (cached_events[i].type == EVENT_TYPE_ALARM) ? "ALARM" : "GENERAL";
        fprintf(file, "%lld|%s|%s\n",
                cached_events[i].timestamp,
                type_str,
                cached_events[i].summary);
    }

    fclose(file);
    return true;
}

void calendar_sync_init(void) {
    if (is_initialized) return;
    load_cache_from_disk();
    calendar_sync_force_fetch();
    is_initialized = true;
}

void calendar_sync_reload(void) {
    load_cache_from_disk();
}

void calendar_sync_force_fetch(void) {
    int status = system(PYTHON_SCRIPT_CMD);
    if (status == 0) {
        load_cache_from_disk();
    }
    last_update_time = get_time_in_ms();
}

void calendar_sync_update(void) {
    if (!is_initialized) return;
    if ((get_time_in_ms() - last_update_time) > UPDATE_INTERVAL_MS) {
        calendar_sync_force_fetch();
    }
}

bool calendar_sync_add_physical_alarm(long long timestamp, const char *label) {
    load_cache_from_disk();

    char formatted_summary[MAX_SUMMARY_LEN];
    const char *safe_lbl = (label && label[0] != '\0') ? label : "Alarm";
    snprintf(formatted_summary, sizeof(formatted_summary), "%s%.50s", PHYSICAL_PREFIX, safe_lbl);

    for (int i = 0; i < cached_event_count; i++) {
        if (cached_events[i].timestamp == timestamp &&
            cached_events[i].type == EVENT_TYPE_ALARM &&
            strncmp(cached_events[i].summary, PHYSICAL_PREFIX, strlen(PHYSICAL_PREFIX)) == 0) {
            snprintf(cached_events[i].summary, sizeof(cached_events[i].summary), "%s", formatted_summary);
            return write_cache_to_disk();
        }
    }

    if (cached_event_count >= MAX_CACHED_EVENTS) {
        return false;
    }

    CalendarEvent *ev = &cached_events[cached_event_count++];
    ev->timestamp = timestamp;
    ev->type = EVENT_TYPE_ALARM;
    snprintf(ev->summary, sizeof(ev->summary), "%s", formatted_summary);

    sort_cached_events();
    return write_cache_to_disk();
}

bool calendar_sync_remove_physical_alarm(long long timestamp) {
    load_cache_from_disk();
    bool changed = false;

    int write_idx = 0;
    for (int i = 0; i < cached_event_count; i++) {
        bool is_phys = (strncmp(cached_events[i].summary, PHYSICAL_PREFIX, strlen(PHYSICAL_PREFIX)) == 0);
        bool match = (timestamp == 0) ? is_phys : (is_phys && cached_events[i].timestamp == timestamp);
        if (match) {
            changed = true;
            continue;
        }
        if (write_idx != i) {
            cached_events[write_idx] = cached_events[i];
        }
        write_idx++;
    }
    cached_event_count = write_idx;

    if (changed) {
        return write_cache_to_disk();
    }
    return true;
}

bool calendar_sync_reschedule_if_repeating(long long timestamp) {
    load_cache_from_disk();
    for (int i = 0; i < cached_event_count; i++) {
        if (cached_events[i].timestamp == timestamp &&
            cached_events[i].type == EVENT_TYPE_ALARM &&
            strncmp(cached_events[i].summary, PHYSICAL_PREFIX, strlen(PHYSICAL_PREFIX)) == 0) {

            const char *tag = cached_events[i].summary + strlen(PHYSICAL_PREFIX);
            const char *rep = NULL;
            if (strncmp(tag, "[DAILY] ", 8) == 0) rep = "DAILY";
            else if (strncmp(tag, "[WEEKDAYS] ", 11) == 0) rep = "WEEKDAYS";
            else if (strncmp(tag, "[WEEKENDS] ", 11) == 0) rep = "WEEKENDS";

            if (rep != NULL) {
                time_t cur_t = (time_t)timestamp;
                struct tm tm_val;
                localtime_r(&cur_t, &tm_val);
                tm_val.tm_isdst = -1;

                tm_val.tm_mday += 1;
                mktime(&tm_val);

                if (strcmp(rep, "WEEKDAYS") == 0) {
                    while (tm_val.tm_wday == 0 || tm_val.tm_wday == 6) {
                        tm_val.tm_mday += 1;
                        mktime(&tm_val);
                    }
                } else if (strcmp(rep, "WEEKENDS") == 0) {
                    while (tm_val.tm_wday >= 1 && tm_val.tm_wday <= 5) {
                        tm_val.tm_mday += 1;
                        mktime(&tm_val);
                    }
                }

                long long next_ts = (long long)mktime(&tm_val);
                cached_events[i].timestamp = next_ts;
                sort_cached_events();
                return write_cache_to_disk();
            } else if (strncmp(tag, "[ONCE] ", 7) == 0) {
                return calendar_sync_remove_physical_alarm(timestamp);
            }
            break;
        }
    }
    return false;
}

int calendar_sync_get_count(void) {
    return cached_event_count;
}

const CalendarEvent* calendar_sync_get_event_at(int index) {
    if (index < 0 || index >= cached_event_count) return NULL;
    return &cached_events[index];
}

const CalendarEvent* calendar_sync_get_next_alarm(void) {
    time_t now = time(NULL);
    for (int i = 0; i < cached_event_count; i++) {
        if (cached_events[i].type == EVENT_TYPE_ALARM && (cached_events[i].timestamp + ALARM_GRACE_SEC) >= (long long)now) {
            return &cached_events[i];
        }
    }
    return NULL;
}

const CalendarEvent* calendar_sync_get_next_general_event(void) {
    time_t now = time(NULL);
    for (int i = 0; i < cached_event_count; i++) {
        if (cached_events[i].type == EVENT_TYPE_GENERAL && cached_events[i].timestamp >= now) {
            return &cached_events[i];
        }
    }
    return NULL;
}

void calendar_sync_cleanup(void) {
    cached_event_count = 0;
    is_initialized = false;
}
