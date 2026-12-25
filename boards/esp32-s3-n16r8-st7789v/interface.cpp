
#include "CYD28_TouchscreenR.h"
#include "core/bus_HAL.h"
#include "core/powerSave.h"
#include "core/utils.h"
#include "hal/device.h"
#include "hal/inputs/touch.h"
#include <Arduino.h>
#include <interface.h>

extern CYD28_TouchR touch; // defined by hal/inputs/touch.cpp

static DeviceTouch touchCfg() {
    DeviceTouch cfg;

    // The XPT2046 reports rotation 2 coordinates
    // rotation:        0      1      2      3
    const bool swapXY[4] = {true, false, true, false};
    const bool mirrorX[4] = {false, false, true, true};
    const bool mirrorY[4] = {false, true, true, false};

    for (int i = 0; i < 4; i++) {
        cfg.SwapXY[i] = swapXY[i];
        cfg.MirrorX[i] = mirrorX[i];
        cfg.MirrorY[i] = mirrorY[i];
    }

    return cfg;
}

void _setup_gpio() {
    bruceConfigPins.irTx = -1;
    bruceConfigPins.irRx = -1;

    bruceConfigPins.rotation = 1;

    bruceConfigPins.badusb_bus = {
        (gpio_num_t)-1,
        (gpio_num_t)-1
    }; // rx, tx (none available)

    // Built-in SD card SPI bus
    // Order: SCK, MISO, MOSI, CS
    bruceConfigPins.SDCARD_bus = {
        (gpio_num_t)12,
        (gpio_num_t)13,
        (gpio_num_t)11,
        (gpio_num_t)9
    };

    // Board's default/generic SPI bus
    bruceConfigPins.outer_bus = {
        (gpio_num_t)12,
        (gpio_num_t)13,
        (gpio_num_t)11,
        (gpio_num_t)-1
    };

    bruceConfigPins.PN532_bus = {
        (gpio_num_t)12,
        (gpio_num_t)13,
        (gpio_num_t)11,
        (gpio_num_t)-1
    };

    pinMode(XPT2046_SPI_CONFIG_CS_GPIO_NUM, OUTPUT);
    digitalWrite(XPT2046_SPI_CONFIG_CS_GPIO_NUM, HIGH);
}

void _post_setup_gpio() {
    // Backlight is directly connected to 3.3V.
    // No GPIO/PWM backlight control is required.

    // Use the shared SPI bus for touchscreen.
    if (!hal_touch_init(touchCfg(), 0, TFT_MOSI == CYD28_TouchR_MOSI)) {
        Serial.println("Touchscreen initialization failed!");
    }
}

void _setBrightness(uint8_t brightval) {
    // Backlight is permanently connected to 3.3V.
    (void)brightval;
}

void InputHandler(void) {
    static unsigned long lastTouch = 0;

    if (millis() - lastTouch > 200 || LongPress) {
        BruceTouchPoint t;

        if (hal_touch_read(touchCfg(), t)) {
            lastTouch = millis();
            hal_touch_apply(t);
        }
    }
}

void powerOff() {}

void checkReboot() {}
