#include "hal/gpio_helper.h"
#include <fcntl.h>
#include <linux/gpio.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static GpioHandle open_line(const char *chip_path, unsigned int line_offset, unsigned int flags, int initial_val) {
    GpioHandle handle = { .fd = -1, .is_output = (flags & GPIOHANDLE_REQUEST_OUTPUT) != 0, .is_valid = false };

    int chip_fd = open(chip_path, O_RDONLY);
    if (chip_fd < 0) {
        return handle;
    }

    struct gpiohandle_request req;
    memset(&req, 0, sizeof(req));
    req.lineoffsets[0] = line_offset;
    req.lines = 1;
    req.flags = flags;
    req.default_values[0] = (unsigned char)(initial_val ? 1 : 0);
    snprintf(req.consumer_label, sizeof(req.consumer_label), "sleep_clock");

    if (ioctl(chip_fd, GPIO_GET_LINEHANDLE_IOCTL, &req) == 0) {
        handle.fd = req.fd;
        handle.is_valid = true;
    }

    close(chip_fd);
    return handle;
}

GpioHandle gpio_open_output(const char *chip_path, unsigned int line_offset, int initial_val) {
    return open_line(chip_path, line_offset, GPIOHANDLE_REQUEST_OUTPUT, initial_val); // Open as output
}

GpioHandle gpio_open_input(const char *chip_path, unsigned int line_offset) {
    return open_line(chip_path, line_offset, GPIOHANDLE_REQUEST_INPUT, 0); // Open as input
}

void gpio_set_value(GpioHandle *handle, int value) {
    if (!handle || !handle->is_valid || !handle->is_output) return;
    struct gpiohandle_data data;
    memset(&data, 0, sizeof(data));
    data.values[0] = (unsigned char)(value ? 1 : 0);
    int ret = ioctl(handle->fd, GPIOHANDLE_SET_LINE_VALUES_IOCTL, &data); // Set the value from the kernel
    (void)ret;
}

int gpio_get_value(GpioHandle *handle) {
    if (!handle || !handle->is_valid) return 0;
    struct gpiohandle_data data;
    memset(&data, 0, sizeof(data));
    if (ioctl(handle->fd, GPIOHANDLE_GET_LINE_VALUES_IOCTL, &data) == 0) { // Grabs value from the kernel
        return (int)data.values[0];
    }
    return 0;
}

void gpio_close(GpioHandle *handle) {
    if (handle && handle->is_valid && handle->fd >= 0) {
        close(handle->fd); // Releases
    }
    if (handle) {
        handle->fd = -1;
        handle->is_valid = false;
    }
}
