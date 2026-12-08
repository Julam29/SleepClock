#include "streak_system.h"
#include "hal/audio.h"
#include "hal/humidifier.h"
#include <assert.h>
#include <stdio.h>

#define STREAK_SAVE_FILE "streak_data.txt"  // Saves the streak on local
#define PUNISHMENT_WAV   "assets/punishment_sound.wav"  // Punishment sound (commented out)

static bool is_initialized = false;
static int current_streak = 0;
static bool punishment_active = false;

// Saves the streak to a txt file by writing
static void save_streak(void) {
    FILE *f = fopen(STREAK_SAVE_FILE, "w");
    if (f) {
        fprintf(f, "%d\n", current_streak);
        fclose(f);
    }
}

// Reads the streak from a txt file
static void load_streak(void) {
    FILE *f = fopen(STREAK_SAVE_FILE, "r");
    if (f) {
        if (fscanf(f, "%d", &current_streak) != 1) {
            current_streak = 0;
        }
        fclose(f);
    }
}

void streak_system_init(void) {
    assert(!is_initialized);
    current_streak = 0;
    punishment_active = false;
    load_streak();
    is_initialized = true;
}

int streak_system_get_count(void) {
    assert(is_initialized);
    return current_streak;
}

void streak_system_record_success(void) {
    assert(is_initialized);
    current_streak++;
    punishment_active = false;
    save_streak();

    humidifier_set_state(true);
}

void streak_system_record_failure(void) {
    assert(is_initialized);
    current_streak = 0;
    punishment_active = true;
    save_streak();

    humidifier_set_state(false);
    audio_play_file(PUNISHMENT_WAV, true);
}

bool streak_system_is_punished(void) {
    assert(is_initialized);
    return punishment_active;
}

void streak_system_clear_punishment(void) {
    assert(is_initialized);
    if (punishment_active) {
        punishment_active = false;
        audio_stop();
    }
}

void streak_system_cleanup(void) {
    assert(is_initialized);
    save_streak();
    is_initialized = false;
}
