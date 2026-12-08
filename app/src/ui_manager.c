#include "ui_manager.h"
#include "alarm_manager.h"
#include "calendar_sync.h"
#include "streak_system.h"
#include "hal/humidifier.h"
#include "hal/joystick.h"
#include "hal/phone_detector.h"
#include "hal/ui_bridge.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define STATUS_PUSH_MS 300LL
#define PHYSICAL_PREFIX "[Physical] "

static bool is_initialized = false;
static joystickDirection last_dir = JOYSTICK_NONE;
static bool last_sel = false;
static long long last_push_ms = 0;

// Return current Unix timestamp in ms
static long long get_time_ms(void) {
    struct timespec spec;
    clock_gettime(CLOCK_REALTIME, &spec);
    return ((long long)spec.tv_sec * 1000LL) + ((long long)spec.tv_nsec / 1000000LL);
}

// Calculates initial alarm timestamp based on date, time, and repetition type
static long long compute_first_occurrence(int y, int mo, int d, int h, int m, const char *rep) {
    struct tm tm_val;
    memset(&tm_val, 0, sizeof(tm_val));
    tm_val.tm_year = y - 1900;
    tm_val.tm_mon = mo - 1;
    tm_val.tm_mday = d;
    tm_val.tm_hour = h;
    tm_val.tm_min = m;
    tm_val.tm_sec = 0;
    tm_val.tm_isdst = -1;
    time_t target_t = mktime(&tm_val);

    time_t now = time(NULL);
    if (target_t < now) {
        tm_val.tm_mday += 1;
        mktime(&tm_val);
    }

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
    return (long long)mktime(&tm_val);
}

// Replaces quotation marks, backslashes, and control characters
// to prevent text from interfering with JSON formatting
static void sanitize_json_text(const char *src, char *dst, size_t dst_size) {
    size_t j = 0;
    for (size_t i = 0; src[i] != '\0' && j + 1 < dst_size; i++) {
        char c = src[i];
        if (c == '"') c = '\'';
        else if (c == '\\') c = '/';
        else if ((unsigned char)c < 32) c = ' ';
        dst[j++] = c;
    }
    dst[j] = '\0';
}

// Joystick controls to navigate webpage
static void handle_joystick(void) {
    joystickDirection dir = get_direction();
    if (dir != last_dir) {
        switch (dir) {
            case JOYSTICK_UP:    ui_bridge_send_action("UP");    break;
            case JOYSTICK_DOWN:  ui_bridge_send_action("DOWN");  break;
            case JOYSTICK_LEFT:  ui_bridge_send_action("LEFT");  break;
            case JOYSTICK_RIGHT: ui_bridge_send_action("RIGHT"); break;
            default: break;
        }
        last_dir = dir;
    }

    bool sel = get_sel_press();
    if (sel && !last_sel) {
        if (alarm_manager_get_state() == STATE_ALARM_RINGING) {
            alarm_manager_dismiss();
        } else {
            ui_bridge_send_action("SELECT");
        }
    }
    last_sel = sel;
}

// Receives UDP commands from UI and calls the correct APP or HAL C functions
static void handle_incoming_commands(void) {
    char cmd[256];
    while (ui_bridge_receive_action(cmd, sizeof(cmd))) {
        if (strcmp(cmd, "DISMISS") == 0) {
            alarm_manager_dismiss();
        } else if (strncmp(cmd, "SNOOZE:", 7) == 0) {
            alarm_manager_snooze(atoi(cmd + 7));
        } else if (strncmp(cmd, "SET_ALARM:", 10) == 0) {
            int h = 0, m = 0, en = 0;
            if (sscanf(cmd + 10, "%d:%d:%d", &h, &m, &en) == 3) {
                alarm_manager_set_manual_alarm(h, m, en != 0);
            }
        } else if (strncmp(cmd, "ADD_ALARM:", 10) == 0) {
            int y = 0, mo = 0, d = 0, h = 0, m = 0;
            char rep[16] = "DAILY";
            int count = sscanf(cmd + 10, "%d:%d:%d:%d:%d:%15s", &y, &mo, &d, &h, &m, rep);
            if (count >= 5 &&
                y >= 1970 && y <= 2100 && mo >= 1 && mo <= 12 &&
                d >= 1 && d <= 31 && h >= 0 && h <= 23 && m >= 0 && m <= 59) {
                if (count < 6) snprintf(rep, sizeof(rep), "DAILY");

                long long ts = compute_first_occurrence(y, mo, d, h, m, rep);
                char lbl[32];
                snprintf(lbl, sizeof(lbl), "[%s] %02d:%02d", rep, h, m);
                calendar_sync_add_physical_alarm(ts, lbl);
            }
        } else if (strncmp(cmd, "SET_DATETIME:", 13) == 0) {
            int y = 0, mo = 0, d = 0, h = 0, m = 0;
            if (sscanf(cmd + 13, "%d:%d:%d:%d:%d", &y, &mo, &d, &h, &m) == 5 &&
                y >= 1970 && y <= 2100 && mo >= 1 && mo <= 12 &&
                d >= 1 && d <= 31 && h >= 0 && h <= 23 && m >= 0 && m <= 59) {
                struct tm tm_val;
                memset(&tm_val, 0, sizeof(tm_val));
                tm_val.tm_year = y - 1900;
                tm_val.tm_mon = mo - 1;
                tm_val.tm_mday = d;
                tm_val.tm_hour = h;
                tm_val.tm_min = m;
                tm_val.tm_sec = 0;
                tm_val.tm_isdst = -1;
                time_t new_t = mktime(&tm_val);
                if (new_t > 0) {
                    struct timespec new_ts = { new_t, 0 };
                    clock_settime(CLOCK_REALTIME, &new_ts);
                    last_push_ms = 0;
                }
            }
        } else if (strncmp(cmd, "DELETE_ALARM:", 13) == 0) {
            long long ts = atoll(cmd + 13);
            calendar_sync_remove_physical_alarm(ts);
        } else if (strncmp(cmd, "SET_BEDTIME:", 12) == 0) {
            int h = 0, m = 0;
            if (sscanf(cmd + 12, "%d:%d", &h, &m) == 2) {
                alarm_manager_set_bedtime(h, m);
            }
        } else if (strcmp(cmd, "HUMIDIFIER:1") == 0) {
            humidifier_set_state(true);
        } else if (strcmp(cmd, "HUMIDIFIER:0") == 0) {
            humidifier_set_state(false);
        } else if (strcmp(cmd, "SYNC_CAL") == 0) {
            calendar_sync_force_fetch();
        }
    }
}

// Collects system information and transforms it into a JSON file to send to the UI
static void push_status_snapshot(void) {
    time_t now = time(NULL);
    struct tm now_tm;
    localtime_r(&now, &now_tm);

    char time_str[16];
    snprintf(time_str, sizeof(time_str), "%02d:%02d:%02d",
             now_tm.tm_hour, now_tm.tm_min, now_tm.tm_sec);

    int b_hr = 0, b_min = 0;
    alarm_manager_get_bedtime(&b_hr, &b_min);

    char next_alarm_str[16] = "--:--";
    char next_alarm_lbl[32] = "None";

    long long active_ts = alarm_manager_get_active_alarm_timestamp();
    const CalendarEvent *next_al = calendar_sync_get_next_alarm();
    if (active_ts <= 0 && next_al) {
        active_ts = next_al->timestamp;
    }

    if (active_ts > 0) {
        time_t al_t = (time_t)active_ts;
        struct tm al_tm;
        localtime_r(&al_t, &al_tm);
        snprintf(next_alarm_str, sizeof(next_alarm_str), "%02d:%02d", al_tm.tm_hour, al_tm.tm_min);
        if (next_al) {
            sanitize_json_text(next_al->summary, next_alarm_lbl, sizeof(next_alarm_lbl));
        } else {
            snprintf(next_alarm_lbl, sizeof(next_alarm_lbl), "Manual");
        }
    }

    char next_ev_safe[32] = "No upcoming events";
    const CalendarEvent *next_ev = calendar_sync_get_next_general_event();
    if (!next_ev) {
        next_ev = next_al;
    }
    if (next_ev) {
        sanitize_json_text(next_ev->summary, next_ev_safe, sizeof(next_ev_safe));
    }

    char alarms_json[1536] = "[";
    int pos = 1;
    bool first = true;
    int added = 0;
    int cal_count = calendar_sync_get_count();
    size_t prefix_len = strlen(PHYSICAL_PREFIX);

    for (int i = 0; i < cal_count && added < 6; i++) {
        const CalendarEvent *ev = calendar_sync_get_event_at(i);
        if (!ev || ev->type != EVENT_TYPE_ALARM || ev->timestamp + 60 <= (long long)now) {
            continue;
        }

        bool is_phys = (strncmp(ev->summary, PHYSICAL_PREFIX, prefix_len) == 0);
        const char *raw_lbl = is_phys ? (ev->summary + prefix_len) : ev->summary;

        const char *rep_str = "ONCE";
        const char *clean_lbl = raw_lbl;
        if (is_phys) {
            if (strncmp(raw_lbl, "[DAILY] ", 8) == 0) { rep_str = "DAILY"; clean_lbl = raw_lbl + 8; }
            else if (strncmp(raw_lbl, "[WEEKDAYS] ", 11) == 0) { rep_str = "WEEKDAYS"; clean_lbl = raw_lbl + 11; }
            else if (strncmp(raw_lbl, "[WEEKENDS] ", 11) == 0) { rep_str = "WEEKENDS"; clean_lbl = raw_lbl + 11; }
            else if (strncmp(raw_lbl, "[ONCE] ", 7) == 0) { rep_str = "ONCE"; clean_lbl = raw_lbl + 7; }
        }

        time_t ct = (time_t)ev->timestamp;
        struct tm c_tm;
        localtime_r(&ct, &c_tm);

        char safe_lbl[28];
        sanitize_json_text(clean_lbl, safe_lbl, sizeof(safe_lbl));

        int n = snprintf(alarms_json + pos, sizeof(alarms_json) - (size_t)pos,
                         "%s{\"id\":%lld,\"src\":\"%s\",\"date\":\"%04d-%02d-%02d\","
                         "\"time\":\"%02d:%02d\",\"label\":\"%s\",\"repeat\":\"%s\",\"en\":true}",
                         first ? "" : ",",
                         ev->timestamp,
                         is_phys ? "MAN" : "CAL",
                         c_tm.tm_year + 1900, c_tm.tm_mon + 1, c_tm.tm_mday,
                         c_tm.tm_hour, c_tm.tm_min,
                         safe_lbl,
                         rep_str);
        if (n > 0 && pos + n < (int)sizeof(alarms_json) - 2) {
            pos += n;
            first = false;
            added++;
        }
    }
    snprintf(alarms_json + pos, sizeof(alarms_json) - (size_t)pos, "]");

    char payload[2048];
    snprintf(payload, sizeof(payload),
             "STATE:{\"type\":\"STATE\",\"time\":\"%s\",\"state\":%d,\"streak\":%d,"
             "\"phone\":%s,\"humidifier\":%s,\"bedtime\":\"%02d:%02d\","
             "\"nextAlarm\":\"%s\",\"nextAlarmLabel\":\"%s\","
             "\"nextEvent\":\"%s\",\"alarms\":%s}",
             time_str,
             (int)alarm_manager_get_state(),
             streak_system_get_count(),
             phone_detector_is_phone_present() ? "true" : "false",
             humidifier_is_on() ? "true" : "false",
             b_hr, b_min,
             next_alarm_str,
             next_alarm_lbl,
             next_ev_safe,
             alarms_json);

    ui_bridge_send_action(payload);
}

void ui_manager_init(void) {
    assert(!is_initialized);
    last_dir = JOYSTICK_NONE;
    last_sel = false;
    last_push_ms = 0;
    is_initialized = true;
}

void ui_manager_update(void) {
    assert(is_initialized);
    handle_joystick();
    handle_incoming_commands();

    long long now_ms = get_time_ms();
    if (now_ms < last_push_ms || now_ms - last_push_ms >= STATUS_PUSH_MS) {
        push_status_snapshot();
        last_push_ms = now_ms;
    }
}

void ui_manager_cleanup(void) {
    assert(is_initialized);
    is_initialized = false;
}
