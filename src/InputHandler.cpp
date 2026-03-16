/**
 * @file InputHandler.cpp
 * @brief Input event handler for button press and long press detection
 * @date 2026-03-12
 */

#include "InputHandler.h"

InputEvent InputHandler::lastEvent = INPUT_NONE;
bool InputHandler::initialized = false;

/**
 * @brief Initialize input handler
 */
void InputHandler::init() {
    if (!initialized) {
        ButtonDriver::init();
        initialized = true;
    }
}

/**
 * @brief Update input handler and check for events
 */
void InputHandler::update() {
    ButtonDriver::update();

    // Check UP button
    if (ButtonDriver::justPressed(PIN_BTN_UP)) {
        lastEvent = INPUT_UP_PRESS;
    } else if (ButtonDriver::getPressDuration(PIN_BTN_UP) > BUTTON_LONG_PRESS_MS) {
        // Only trigger long press once
        if (lastEvent != INPUT_UP_LONG_PRESS) {
            lastEvent = INPUT_UP_LONG_PRESS;
        }
    }

    // Check DOWN button
    if (ButtonDriver::justPressed(PIN_BTN_DOWN)) {
        lastEvent = INPUT_DOWN_PRESS;
    } else if (ButtonDriver::getPressDuration(PIN_BTN_DOWN) > BUTTON_LONG_PRESS_MS) {
        // Only trigger long press once
        if (lastEvent != INPUT_DOWN_LONG_PRESS) {
            lastEvent = INPUT_DOWN_LONG_PRESS;
        }
    }

    // Check MODE button
    if (ButtonDriver::justPressed(PIN_BTN_MODE)) {
        lastEvent = INPUT_MODE_PRESS;
    } else if (ButtonDriver::getPressDuration(PIN_BTN_MODE) > BUTTON_LONG_PRESS_MS) {
        // Only trigger long press once
        if (lastEvent != INPUT_MODE_LONG_PRESS) {
            lastEvent = INPUT_MODE_LONG_PRESS;
        }
    }
}

/**
 * @brief Get the last input event
 */
InputEvent InputHandler::getEvent() {
    return lastEvent;
}

/**
 * @brief Clear the last input event
 */
void InputHandler::clearEvent() {
    lastEvent = INPUT_NONE;
}

/**
 * @brief Check if there is a pending event
 */
bool InputHandler::hasEvent() {
    return lastEvent != INPUT_NONE;
}
