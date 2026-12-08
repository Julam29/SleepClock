#include "hal/phone_detector.h"
#include "hal/gpio_helper.h"
#include <assert.h>
#include <dirent.h>
#include <stdio.h>
#include <string.h>

#define TARGET_USB_VENDOR_ID "ANY"
#define USB_SYSFS_DIR        "/sys/bus/usb/devices"

// Set to 1 only when a physical switch/sensor is wired to PHONE_GPIO_LINE
#define ENABLE_GPIO_FALLBACK 0
#define PHONE_GPIO_CHIP      "/dev/gpiochip0"
#define PHONE_GPIO_LINE      25

static bool is_initialized = false;
#if ENABLE_GPIO_FALLBACK
static GpioHandle phone_gpio;
#endif

static bool check_usb_sysfs(void) {
    DIR *dir = opendir(USB_SYSFS_DIR);
    if (!dir) return false;

    bool found = false;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_name[0] == '.') continue;

        // Skip USB hubs (bDeviceClass "09" covers 1d6b root hubs, 0451 TI hubs, and external hubs)
        char class_path[512];
        snprintf(class_path, sizeof(class_path), "%s/%.250s/bDeviceClass", USB_SYSFS_DIR, entry->d_name);
        FILE *cf = fopen(class_path, "r");
        if (!cf) continue;

        char dev_class[16] = {0};
        bool is_hub = false;
        if (fgets(dev_class, sizeof(dev_class), cf) != NULL) {
            dev_class[strcspn(dev_class, "\r\n")] = '\0';
            if (strcmp(dev_class, "09") == 0) {
                is_hub = true;
            }
        }
        fclose(cf);
        if (is_hub) continue;

        char vendor_path[512];
        snprintf(vendor_path, sizeof(vendor_path), "%s/%.250s/idVendor", USB_SYSFS_DIR, entry->d_name);

        FILE *f = fopen(vendor_path, "r");
        if (!f) continue;

        char vid[16] = {0};
        if (fgets(vid, sizeof(vid), f) != NULL) {
            vid[strcspn(vid, "\r\n")] = '\0';

            if (strcmp(vid, "1d6b") != 0 && strcmp(vid, "0451") != 0 && strlen(vid) > 0) {
                if (strcmp(TARGET_USB_VENDOR_ID, "ANY") == 0 ||
                    strcmp(vid, TARGET_USB_VENDOR_ID) == 0) {
                    found = true;
                }
            }
        }
        fclose(f);
        if (found) break;
    }

    closedir(dir);
    return found;
}

void phone_detector_init(void) {
    assert(!is_initialized);
#if ENABLE_GPIO_FALLBACK
    phone_gpio = gpio_open_input(PHONE_GPIO_CHIP, PHONE_GPIO_LINE);
#endif
    is_initialized = true;
}

bool phone_detector_is_phone_present(void) {
    assert(is_initialized);
    if (check_usb_sysfs()) { // Checks whether a phone is truly plugged in
        return true;    // Returns true stating it is plugged in
    }
#if ENABLE_GPIO_FALLBACK
    if (phone_gpio.is_valid && gpio_get_value(&phone_gpio) == 1) {
        return true;
    }
#endif
    return false;
}

void phone_detector_cleanup(void) {
    assert(is_initialized);
#if ENABLE_GPIO_FALLBACK
    gpio_close(&phone_gpio);
#endif
    is_initialized = false;
}