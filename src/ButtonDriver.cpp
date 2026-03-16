/**
 * @file ButtonDriver.cpp
 * @brief Button input driver with debounce and press detection
 * @date 2026-03-12
 */

#include "ButtonDriver.h"

bool ButtonDriver::lastState[NUM_BUTTONS] = {false, false, false};
bool ButtonDriver::currentState[NUM_BUTTONS] = {false, false, false};
bool ButtonDriver::justPressedFlag[NUM_BUTTONS] = {false, false, false};
bool ButtonDriver::justReleasedFlag[NUM_BUTTONS] = {false, false, false};
unsigned long ButtonDriver::lastDebounceTime[NUM_BUTTONS] = {0, 0, 0};
unsigned long ButtonDriver::pressStartTime[NUM_BUTTONS] = {0, 0, 0};

/**
 * @brief Initialize button pins
 */
void ButtonDriver::init() {
    // Configure button pins with internal pull-up (active LOW)
    pinMode(PIN_BTN_UP, INPUT_PULLUP);
    pinMode(PIN_BTN_DOWN, INPUT_PULLUP);
    pinMode(PIN_BTN_MODE, INPUT_PULLUP);

    // Initialize state arrays
    for (int i = 0; i < NUM_BUTTONS; i++) {
        lastState[i] = true;   // Pull-up = HIGH = not pressed
        currentState[i] = true;
        justPressedFlag[i] = false;
        justReleasedFlag[i] = false;
        lastDebounceTime[i] = 0;
        pressStartTime[i] = 0;
    }
}

/**
 * @brief Update all button states
 */
void ButtonDriver::update() {
    debounceButton(PIN_BTN_UP);
    debounceButton(PIN_BTN_DOWN);
    debounceButton(PIN_BTN_MODE);
}

/**
 * @brief Get current button state
 */
ButtonState ButtonDriver::getButtonState(uint8_t pin) {
    uint8_t idx = getPinIndex(pin);
    ButtonState state;
    state.pressed = !currentState[idx];  // Active LOW
    state.justPressed = justPressedFlag[idx];
    state.justReleased = justReleasedFlag[idx];
    state.pressDurationMs = (currentState[idx] == false) ? (millis() - pressStartTime[idx]) : 0;

    // Clear one-cycle flags after reading
    justPressedFlag[idx] = false;
    justReleasedFlag[idx] = false;

    return state;
}

/**
 * @brief Check if button was just pressed
 */
bool ButtonDriver::justPressed(uint8_t pin) {
    return justPressedFlag[getPinIndex(pin)];
}

/**
 * @brief Check if button was just released
 */
bool ButtonDriver::justReleased(uint8_t pin) {
    return justReleasedFlag[getPinIndex(pin)];
}

/**
 * @brief Get current press duration
 */
unsigned long ButtonDriver::getPressDuration(uint8_t pin) {
    uint8_t idx = getPinIndex(pin);
    if (currentState[idx] == false) {  // Active LOW: pressed
        return millis() - pressStartTime[idx];
    }
    return 0;
}

/**
 * @brief Debounce button input
 */
void ButtonDriver::debounceButton(uint8_t pin) {
    uint8_t idx = getPinIndex(pin);
    bool reading = (digitalRead(pin) == LOW);  // Active LOW

    // If state changed, reset debounce timer
    if (reading != lastState[idx]) {
        lastDebounceTime[idx] = millis();
    }

    // Only update if debounce delay passed
    if ((millis() - lastDebounceTime[idx]) > BUTTON_DEBOUNCE_MS) {
        // Check if button state actually changed
        if (reading != currentState[idx]) {
            currentState[idx] = reading;

            // Set one-cycle flags
            if (currentState[idx] == false) {  // Just pressed (active LOW)
                justPressedFlag[idx] = true;
                pressStartTime[idx] = millis();
            } else {  // Just released
                justReleasedFlag[idx] = true;
            }
        }
    }

    lastState[idx] = reading;
}

/**
 * @brief Convert pin to button index
 */
uint8_t ButtonDriver::getPinIndex(uint8_t pin) {
    switch (pin) {
        case PIN_BTN_UP:
            return BTN_IDX_UP;
        case PIN_BTN_DOWN:
            return BTN_IDX_DOWN;
        case PIN_BTN_MODE:
            return BTN_IDX_MODE;
        default:
            return BTN_IDX_UP;
    }
}
