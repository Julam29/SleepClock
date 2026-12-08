#include "hal/humidifier.h"
#include "hal/gpio_helper.h"
#include <assert.h>
#include <time.h>

#define HUMIDIFIER_PWR_CHIP  "/dev/gpiochip0"
#define HUMIDIFIER_PWR_LINE  23

#define HUMIDIFIER_BTN_CHIP  "/dev/gpiochip0"
#define HUMIDIFIER_BTN_LINE  26

#define USE_POWER_SWITCH     1
#define CLICKS_TO_TURN_OFF   2

static bool is_initialized = false;
static bool current_state = false;
static GpioHandle pwr_handle;
static GpioHandle btn_handle;

static void sleep_ms(long ms) {
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

static void pulse_pcb_button(void) {
    gpio_set_value(&btn_handle, 1);
    sleep_ms(100);
    gpio_set_value(&btn_handle, 0);
}

void humidifier_init(void) {
    assert(!is_initialized);
#if USE_POWER_SWITCH
    pwr_handle = gpio_open_output(HUMIDIFIER_PWR_CHIP, HUMIDIFIER_PWR_LINE, 0);
#endif
    btn_handle = gpio_open_output(HUMIDIFIER_BTN_CHIP, HUMIDIFIER_BTN_LINE, 0);
    current_state = false;
    is_initialized = true;
}

void humidifier_set_state(bool on) {
    assert(is_initialized);
    if (on == current_state) {
        return;
    }

    current_state = on;

#if USE_POWER_SWITCH
    if (on) {
        gpio_set_value(&pwr_handle, 1);
        sleep_ms(150);
        pulse_pcb_button();
    } else {
        gpio_set_value(&pwr_handle, 0);
    }
#else
    if (on) {
        pulse_pcb_button();
    } else {
        for (int i = 0; i < CLICKS_TO_TURN_OFF; i++) {
            pulse_pcb_button();
            sleep_ms(150);
        }
    }
#endif
}

bool humidifier_is_on(void) {
    assert(is_initialized);
    return current_state;
}

void humidifier_cleanup(void) {
    assert(is_initialized);
    humidifier_set_state(false);
#if USE_POWER_SWITCH
    gpio_close(&pwr_handle);
#endif
    gpio_close(&btn_handle);
    is_initialized = false;
}
