/*
HAL implementation of the analog joystick. Reads the joystick x and y axis
through the MCP3208s 12-bit ADC using SPI. A direction is specified when movement
of the joystick reaches the distance threshold of the maximum distance, which is
specified as 80%. The maximum values of the joystick are auto-calibrated.
*/
#include "joystick.h"
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/spi/spidev.h>
#include <gpiod.h>

#define SPI_DEVICE "/dev/spidev0.0"
#define GPIO_CHIP_PATH "/dev/gpiochip1"
#define BUTTON_LINE 42

#define CHANNEL_X    0
#define CHANNEL_Y    1
#define CENTER       2048
#define THRESHOLD    0.80

static bool isInitialized = false;
static int spiFd = -1;

static struct gpiod_chip *button_chip = NULL;
static struct gpiod_line_request *button_request = NULL;

static int xMin = 1000, xMax = 3000;
static int yMin = 1000, yMax = 3000;

void joystick_init(void) {
    assert(!isInitialized);

    spiFd = open(SPI_DEVICE, O_RDWR);
    if (spiFd < 0) {
        perror("Joystick: cannot open " SPI_DEVICE);
        exit(EXIT_FAILURE);
    }

    uint8_t mode = SPI_MODE_0;
    if (ioctl(spiFd, SPI_IOC_WR_MODE, &mode) < 0) {
        perror("Joystick: cannot set SPI mode");
        exit(EXIT_FAILURE);
    }

    button_chip = gpiod_chip_open(GPIO_CHIP_PATH);
    if (!button_chip) {
        perror("Joystick: cannot open GPIO chip");
        exit(EXIT_FAILURE);
    }

    struct gpiod_line_settings *settings = gpiod_line_settings_new();
    gpiod_line_settings_set_direction(settings, GPIOD_LINE_DIRECTION_INPUT);
    gpiod_line_settings_set_bias(settings, GPIOD_LINE_BIAS_PULL_UP);

    struct gpiod_line_config *line_cfg = gpiod_line_config_new();
    unsigned int offsets[1] = { BUTTON_LINE };
    gpiod_line_config_add_line_settings(line_cfg, offsets, 1, settings);

    struct gpiod_request_config *req_cfg = gpiod_request_config_new();
    gpiod_request_config_set_consumer(req_cfg, "sleepclock-sel");

    button_request = gpiod_chip_request_lines(button_chip, req_cfg, line_cfg);
    if (!button_request) {
        perror("Joystick: cannot request GPIO line for SEL button");
        exit(EXIT_FAILURE);
    }

    gpiod_request_config_free(req_cfg);
    gpiod_line_config_free(line_cfg);
    gpiod_line_settings_free(settings);

    isInitialized = true;
}

void joystick_cleanup(void) {
    assert(isInitialized);
    close(spiFd);
    spiFd = -1;
    if (button_request) gpiod_line_request_release(button_request);
    if (button_chip) gpiod_chip_close(button_chip);
    isInitialized = false;
}

static int readChannel(int ch) {
    uint8_t tx[3] = { (uint8_t)(0x06 | (ch >> 2)), (uint8_t)((ch & 3) << 6), 0 };
    uint8_t rx[3] = { 0, 0, 0 };
    struct spi_ioc_transfer t = {
        .tx_buf = (uintptr_t)tx,
        .rx_buf = (uintptr_t)rx,
        .len = 3,
        .speed_hz = 1000000,
        .bits_per_word = 8,
    };

    if (ioctl(spiFd, SPI_IOC_MESSAGE(1), &t) < 0) {
        perror("Joystick: SPI read failed");
        exit(EXIT_FAILURE);
    }
    return ((rx[1] & 0x0F) << 8) | rx[2];
}

joystickDirection get_direction(void) {
    assert(isInitialized);

    int x = readChannel(CHANNEL_X);
    int y = readChannel(CHANNEL_Y);
    double dx;
    double dy;

    if (x > xMax) xMax = x;
    if (x < xMin) xMin = x;
    if (y > yMax) yMax = y;
    if (y < yMin) yMin = y;

    if (x >= CENTER) {
        dx = (double)(x - CENTER) / (double)(xMax - CENTER);
    } else {
        dx = -(double)(CENTER - x) / (double)(CENTER - xMin);
    }

    if (y >= CENTER) {
        dy = (double)(y - CENTER) / (double)(yMax - CENTER);
    } else {
        dy = -(double)(CENTER - y) / (double)(CENTER - yMin);
    }

    double abs_dx = fabs(dx);
    double abs_dy = fabs(dy);

    if (abs_dx < (1 - THRESHOLD) && abs_dy < (1 - THRESHOLD)) return JOYSTICK_CENTER;

    if (abs_dx < THRESHOLD && abs_dy < THRESHOLD) {
        return JOYSTICK_NONE;
    }

    if (abs_dx >= abs_dy) {
        if (dx > 0) {
            return JOYSTICK_RIGHT;
        } else {
            return JOYSTICK_LEFT;
        }
    } else {
        if (dy > 0) {
            return JOYSTICK_UP;
        } else {
            return JOYSTICK_DOWN;
        }
    }
}

bool get_sel_press(void) {
    assert(isInitialized);
    int value = gpiod_line_request_get_value(button_request, BUTTON_LINE);

    if (value < 0) {
        perror("Joystick: failed to read SEL button");
        return false;
    }
    return (value == 0);
}
