#include "alarm_manager.h"
#include "calendar_sync.h"
#include "streak_system.h"
#include "hal/audio.h"
#include "hal/humidifier.h"
#include "hal/phone_detector.h"
#include <assert.h>
#include <time.h>

#define ALARM_WAV          "assets/alarm_sound.wav" // The og sound for alarm
#define DEFAULT_BED_HOUR   23                       // Default to 11 pm
#define DEFAULT_BED_MIN    0                        // Precisely 11:00 pm
#define ALARM_WINDOW_SEC   60

static bool is_initialized = false;
static SystemState current_state = STATE_IDLE;

static int manual_hour = 7;
static int manual_minute = 30;
static bool manual_enabled = false;

static int bedtime_hour = DEFAULT_BED_HOUR;
static int bedtime_minute = DEFAULT_BED_MIN;

static long long active_alarm_ts = 0;
static long long snooze_until_ts = 0;
static long long last_handled_alarm_ts = 0;
static int last_bedtime_eval_yday = -1;

// Calculate Unix timestamp for the next daily alarm
static long long compute_next_daily_ts(int hour, int minute, time_t now, long long handled_ts) {
    struct tm target_tm;
    localtime_r(&now, &target_tm);
    target_tm.tm_hour = hour;
    target_tm.tm_min = minute;
    target_tm.tm_sec = 0;
    target_tm.tm_isdst = -1;

    long long candidate = (long long)mktime(&target_tm);
    if ((long long)now >= candidate + ALARM_WINDOW_SEC || candidate == handled_ts) {
        target_tm.tm_mday += 1;
        candidate = (long long)mktime(&target_tm);
    }
    return candidate;
}

// Compares calendar, manual, and snooze alarms to determine which comes next
static void refresh_active_alarm_timestamp(time_t now) {
    long long cal_ts = 0;
    const CalendarEvent *cal_alarm = calendar_sync_get_next_alarm();
    if (cal_alarm && cal_alarm->timestamp != last_handled_alarm_ts) {
        cal_ts = cal_alarm->timestamp;
    }

    long long man_ts = 0;
    if (manual_enabled) {
        man_ts = compute_next_daily_ts(manual_hour, manual_minute, now, last_handled_alarm_ts);
    }

    long long chosen = 0;
    if (cal_ts > 0 && man_ts > 0) {
        chosen = (cal_ts < man_ts) ? cal_ts : man_ts;
    } else if (cal_ts > 0) {
        chosen = cal_ts;
    } else {
        chosen = man_ts;
    }

    if (snooze_until_ts > 0 && (chosen == 0 || snooze_until_ts < chosen)) {
        chosen = snooze_until_ts;
    }

    active_alarm_ts = chosen;
}

// Check whether the phone is plugged in at the moment of bedtime for reward/punishment
static void evaluate_bedtime(time_t now) {
    struct tm now_tm;
    localtime_r(&now, &now_tm);

    struct tm bed_tm = now_tm;
    bed_tm.tm_hour = bedtime_hour;
    bed_tm.tm_min = bedtime_minute;
    bed_tm.tm_sec = 0;
    bed_tm.tm_isdst = -1;
    time_t bed_ts = mktime(&bed_tm);

    if (now >= bed_ts && (now - bed_ts) < ALARM_WINDOW_SEC && last_bedtime_eval_yday != now_tm.tm_yday) {
        last_bedtime_eval_yday = now_tm.tm_yday;
        if (phone_detector_is_phone_present()) {
            streak_system_record_success();
            current_state = STATE_SLEEPING_REWARD;
        } else {
            streak_system_record_failure();
            current_state = STATE_BEDTIME_PUNISHMENT;
        }
    }

    if (current_state == STATE_BEDTIME_PUNISHMENT && phone_detector_is_phone_present()) {
        streak_system_clear_punishment();
        humidifier_set_state(true);
        current_state = STATE_SLEEPING_REWARD;
    }
}

void alarm_manager_init(void) {
    assert(!is_initialized);
    current_state = STATE_IDLE;
    active_alarm_ts = 0;
    snooze_until_ts = 0;
    last_handled_alarm_ts = 0;
    last_bedtime_eval_yday = -1;
    is_initialized = true;
}

void alarm_manager_update(void) {
    assert(is_initialized);
    time_t now = time(NULL);

    refresh_active_alarm_timestamp(now);

    if (current_state != STATE_ALARM_RINGING && active_alarm_ts > 0 && (long long)now >= active_alarm_ts) {
        streak_system_clear_punishment();
        humidifier_set_state(false);
        audio_play_file(ALARM_WAV, true);
        current_state = STATE_ALARM_RINGING;
        return;
    }

    if (current_state != STATE_ALARM_RINGING) {
        evaluate_bedtime(now);
    }
}

void alarm_manager_dismiss(void) {
    assert(is_initialized);
    audio_stop();
    if (snooze_until_ts > 0 && active_alarm_ts == snooze_until_ts) {
        snooze_until_ts = 0;
    } else if (active_alarm_ts > 0) {
        last_handled_alarm_ts = active_alarm_ts;
        calendar_sync_reschedule_if_repeating(active_alarm_ts);
    }
    snooze_until_ts = 0;
    current_state = STATE_IDLE;
}

void alarm_manager_snooze(int minutes) {
    assert(is_initialized);
    if (minutes <= 0) minutes = 5;
    audio_stop();
    if (active_alarm_ts > 0 && active_alarm_ts != snooze_until_ts) {
        last_handled_alarm_ts = active_alarm_ts;
    }
    snooze_until_ts = (long long)time(NULL) + ((long long)minutes * 60LL);
    current_state = STATE_IDLE;
}

void alarm_manager_set_manual_alarm(int hour, int minute, bool enabled) {
    assert(is_initialized);
    if (hour >= 0 && hour <= 23) manual_hour = hour;
    if (minute >= 0 && minute <= 59) manual_minute = minute;
    manual_enabled = enabled;
    last_handled_alarm_ts = 0;
}

void alarm_manager_get_manual_alarm(int *hour, int *minute, bool *enabled) {
    assert(is_initialized);
    if (hour) *hour = manual_hour;
    if (minute) *minute = manual_minute;
    if (enabled) *enabled = manual_enabled;
}

void alarm_manager_set_bedtime(int hour, int minute) {
    assert(is_initialized);
    if (hour >= 0 && hour <= 23) bedtime_hour = hour;
    if (minute >= 0 && minute <= 59) bedtime_minute = minute;
    last_bedtime_eval_yday = -1;
}

void alarm_manager_get_bedtime(int *hour, int *minute) {
    assert(is_initialized);
    if (hour) *hour = bedtime_hour;
    if (minute) *minute = bedtime_minute;
}

SystemState alarm_manager_get_state(void) {
    assert(is_initialized);
    return current_state;
}

long long alarm_manager_get_active_alarm_timestamp(void) {
    assert(is_initialized);
    return active_alarm_ts;
}

void alarm_manager_cleanup(void) {
    assert(is_initialized);
    audio_stop();
    is_initialized = false;
}
