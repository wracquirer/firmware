
/*
 * ============================================================================
 * ESP32-S3-WROOM-1-N16R8
 * Bruce Firmware - Custom Board Interface
 *
 * Display       : ST7789V 240x320
 * Touch         : XPT2046 Resistive Touch
 * Storage       : Built-in SPI MicroSD
 * Flash         : 16 MB
 * PSRAM         : 8 MB OPI
 *
 * SPI BUS:
 *   SCK         : GPIO 12
 *   MOSI        : GPIO 11
 *   MISO        : GPIO 13
 *
 * TFT:
 *   CS          : GPIO 14
 *   DC          : GPIO 8
 *   RST         : GPIO 6
 *   BACKLIGHT   : GPIO 15 (PWM)
 *
 * XPT2046:
 *   CS          : GPIO 10
 *   IRQ         : GPIO 5
 *
 * SD CARD:
 *   CS          : GPIO 9
 *
 * BUTTONS (Active LOW, connected to GND):
 *   LEFT        : GPIO 1
 *   RIGHT       : GPIO 2
 *   SELECT      : GPIO 21
 *   BACK        : GPIO 47
 *
 * ADDITIONAL INPUT:
 *   Capacitive Touch : GPIO 48 (Active HIGH)
 *
 * AUDIO:
 *   Passive Buzzer   : GPIO 7
 * ============================================================================
 */

#include <Arduino.h>
#include <interface.h>

#include "CYD28_TouchscreenR.h"

#include "core/bus_HAL.h"
#include "core/powerSave.h"
#include "core/utils.h"

#include "hal/device.h"
#include "hal/bright/bright.h"
#include "hal/inputs/buttons.h"
#include "hal/inputs/touch.h"

#include <globals.h>

// XPT2046 touch object defined by Bruce HAL.
extern CYD28_TouchR touch;


// ============================================================================
// GPIO DEFINITIONS
// ============================================================================

#define BTN_LEFT          1
#define BTN_RIGHT         2
#define BTN_SELECT        21
#define BTN_BACK          47

#define CAP_TOUCH_PIN     48
#define CAP_TOUCH_ACTIVE  HIGH

#define TFT_BACKLIGHT_PIN TFT_BL
#define BUZZER_PIN        7

#define TOUCH_DEBOUNCE_MS 250


// ============================================================================
// TOUCHSCREEN CONFIGURATION
// ============================================================================

static DeviceTouch touchCfg() {

    DeviceTouch cfg;

    /*
     * XPT2046 coordinate transformation.
     * Preserve the original working rotation mapping.
     *
     * Rotation: 0  1  2  3
     */

    const bool swapXY[4] = {
        true, false, true, false
    };

    const bool mirrorX[4] = {
        false, false, true, true
    };

    const bool mirrorY[4] = {
        false, true, true, false
    };

    for (int i = 0; i < 4; i++) {

        cfg.SwapXY[i] = swapXY[i];
        cfg.MirrorX[i] = mirrorX[i];
        cfg.MirrorY[i] = mirrorY[i];

    }

    return cfg;
}


// ============================================================================
// PHYSICAL BUTTON CONFIGURATION
// ============================================================================

static DeviceButtons buttonsCfg() {

    DeviceButtons cfg;

    // Navigation buttons
    cfg.btn1 = BTN_LEFT;
    cfg.btn2 = BTN_RIGHT;

    // Not physically connected
    cfg.btn3 = -1;
    cfg.btn4 = -1;

    // Select and Back
    cfg.btn5 = BTN_SELECT;
    cfg.btn6 = BTN_BACK;

    // Buttons connect GPIO to GND
    cfg.pullup = true;
    cfg.activeHigh = false;

    return cfg;
}


// ============================================================================
// CAPACITIVE TOUCH INPUT
// ============================================================================

static void pollCapacitiveTouch() {

    static bool previousState = false;
    static unsigned long lastTouchTime = 0;

    const bool currentState =
        (digitalRead(CAP_TOUCH_PIN) == CAP_TOUCH_ACTIVE);

    // Detect a new touch (rising edge)
    if (currentState && !previousState) {

        const unsigned long now = millis();

        if (now - lastTouchTime >= TOUCH_DEBOUNCE_MS) {

            lastTouchTime = now;

            /*
             * If the screen is sleeping, the first touch
             * only wakes it up.
             *
             * Otherwise, request return to the main menu.
             */

            if (!wakeUpScreen()) {

                AnyKeyPress = true;
                returnToMenu = true;

            }

        }

    }

    previousState = currentState;
}


// ============================================================================
// INITIAL GPIO SETUP
// ============================================================================

void _setup_gpio() {

    // ------------------------------------------------------------------------
    // Unavailable hardware
    // ------------------------------------------------------------------------

    bruceConfigPins.irTx = -1;
    bruceConfigPins.irRx = -1;

    bruceConfigPins.rotation = 1;

    // No BadUSB UART hardware
    bruceConfigPins.badusb_bus = {
        (gpio_num_t)-1,
        (gpio_num_t)-1
    };


    // ------------------------------------------------------------------------
    // Built-in MicroSD SPI bus
    //
    // Order: SCK, MISO, MOSI, CS
    // ------------------------------------------------------------------------

    bruceConfigPins.SDCARD_bus = {
        (gpio_num_t)12,
        (gpio_num_t)13,
        (gpio_num_t)11,
        (gpio_num_t)9
    };


    // ------------------------------------------------------------------------
    // Generic external SPI bus
    //
    // Order: SCK, MISO, MOSI, CS
    // ------------------------------------------------------------------------

    bruceConfigPins.outer_bus = {
        (gpio_num_t)12,
        (gpio_num_t)13,
        (gpio_num_t)11,
        (gpio_num_t)-1
    };


    // ------------------------------------------------------------------------
    // PN532 SPI bus
    // ------------------------------------------------------------------------

    bruceConfigPins.PN532_bus = {
        (gpio_num_t)12,
        (gpio_num_t)13,
        (gpio_num_t)11,
        (gpio_num_t)-1
    };


    // ------------------------------------------------------------------------
    // Passive buzzer
    // ------------------------------------------------------------------------

    bruceConfigPins.buzzer = BUZZER_PIN;


    // ------------------------------------------------------------------------
    // XPT2046 chip-select initialization
    // ------------------------------------------------------------------------

    pinMode(XPT2046_SPI_CONFIG_CS_GPIO_NUM, OUTPUT);

    digitalWrite(
        XPT2046_SPI_CONFIG_CS_GPIO_NUM,
        HIGH
    );


    // ------------------------------------------------------------------------
    // Physical buttons
    // ------------------------------------------------------------------------

    hal_buttons_init(buttonsCfg(), 6);


    // ------------------------------------------------------------------------
    // Capacitive touch module
    //
    // Assumes a typical TTP223 module:
    // HIGH = touched
    // LOW  = not touched
    // ------------------------------------------------------------------------

    pinMode(CAP_TOUCH_PIN, INPUT);

}


// ============================================================================
// POST DISPLAY INITIALIZATION
// ============================================================================

void _post_setup_gpio() {

    // ------------------------------------------------------------------------
    // TFT backlight PWM initialization
    //
    // Must run after TFT initialization.
    // GPIO15 is configured by TFT_BL in the .ini file.
    // ------------------------------------------------------------------------

    hal_bright_attach(TFT_BACKLIGHT_PIN);

    // Start with full brightness.
    // Bruce applies the saved brightness setting afterwards.
    hal_bright_set(TFT_BACKLIGHT_PIN, 100);


    // ------------------------------------------------------------------------
    // XPT2046 touchscreen initialization
    //
    // Reuse the TFT SPI bus.
    // ------------------------------------------------------------------------

    if (!hal_touch_init(
            touchCfg(),
            0,
            TFT_MOSI == CYD28_TouchR_MOSI
        )) {

        Serial.println(
            "Touchscreen initialization failed!"
        );

    } else {

        Serial.println(
            "Touchscreen initialized successfully."
        );

    }

}


// ============================================================================
// BRIGHTNESS CONTROL
// ============================================================================

void _setBrightness(uint8_t brightval) {

    // Keep brightness within 0-100%.
    if (brightval > 100) {
        brightval = 100;
    }

    hal_bright_set(
        TFT_BACKLIGHT_PIN,
        brightval
    );

}


// ============================================================================
// INPUT HANDLER
// ============================================================================

void InputHandler(void) {

    // ------------------------------------------------------------------------
    // 1. Physical buttons
    //
    // btn1 = LEFT
    // btn2 = RIGHT
    // btn5 = SELECT
    // btn6 = BACK
    // ------------------------------------------------------------------------

    hal_buttons_poll_6(buttonsCfg());


    // ------------------------------------------------------------------------
    // 2. Capacitive touch input
    //
    // A new touch requests return to the main menu.
    // ------------------------------------------------------------------------

    pollCapacitiveTouch();


    // ------------------------------------------------------------------------
    // 3. XPT2046 touchscreen
    //
    // Rate-limit SPI touch reads.
    // LongPress allows continuous touch tracking.
    // ------------------------------------------------------------------------

    static unsigned long lastTouchRead = 0;

    if (
        millis() - lastTouchRead > 200 ||
        LongPress
    ) {

        BruceTouchPoint t;

        if (hal_touch_read(touchCfg(), t)) {

            lastTouchRead = millis();

            hal_touch_apply(t);

        }

    }

}


// ============================================================================
// END OF BOARD INTERFACE
// ============================================================================
