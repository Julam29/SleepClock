#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <time.h>

#include "alarm_manager.h"
#include "calendar_sync.h"
#include "streak_system.h"
#include "ui_manager.h"

#include "hal/audio.h"
#include "hal/humidifier.h"
#include "hal/joystick.h"
#include "hal/phone_detector.h"
#include "hal/ui_bridge.h"

#define LOOP_SLEEP_MS 50L

static volatile sig_atomic_t keep_running = 1;

static void handle_signal(int sig) {
    (void)sig;
    keep_running = 0;
}

static void sleep_ms(long ms) {
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

int main(void) {
    struct sigaction sa;
    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    printf("Starting Smart Sleep & Alarm System...\n");

    audio_init();
    humidifier_init();
    phone_detector_init();
    joystick_init();
    ui_bridge_init();

    calendar_sync_init();
    streak_system_init();
    alarm_manager_init();
    ui_manager_init();

    while (keep_running) {
        calendar_sync_update();
        alarm_manager_update();
        ui_manager_update();
        sleep_ms(LOOP_SLEEP_MS);
    }

    printf("\nShutting down cleanly...\n");

    ui_manager_cleanup();
    alarm_manager_cleanup();
    streak_system_cleanup();
    calendar_sync_cleanup();

    ui_bridge_cleanup();
    joystick_cleanup();
    phone_detector_cleanup();
    humidifier_cleanup();
    audio_cleanup();

    return 0;
}
