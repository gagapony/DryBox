/**
 * @file InputHandler.cpp
 * @brief Input event handler for button press and long press detection
 * @date 2026-03-12
 * @version 3.2 - Simplified: UP/DOWN adjust temp in MANUAL mode only
 */

#include "InputHandler.h"
#include "ControlSystem.h"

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

/**
 * @brief Process input event directly in InputHandler (NEW - v3.2)
 * Simplified: UP/DOWN adjust temperature only in MANUAL mode
 */
void InputHandler::processEvent(InputEvent event) {
    OperatingMode currentMode = ControlSystem::getMode();

    switch (event) {
        case INPUT_UP_PRESS:
        case INPUT_DOWN_PRESS:
            // Only adjust temperature in MANUAL mode
            if (currentMode == MODE_MANUAL) {
                float currentTarget = ControlSystem::getTargetTemp();
                float newTarget = (event == INPUT_UP_PRESS) ?
                                  currentTarget + TEMP_STEP_C :
                                  currentTarget - TEMP_STEP_C;
                ControlSystem::setTargetTemp(newTarget);
            }
            // AUTO/READONLY: do nothing (buttons disabled)
            break;

        case INPUT_MODE_PRESS:
            // Short press: cycle modes (AUTO → MANUAL → READONLY → AUTO)
            {
                OperatingMode newMode = (OperatingMode)((currentMode + 1) % NUM_MODES);
                ControlSystem::setMode(newMode);
            }
            break;

        case INPUT_UP_LONG_PRESS:
        case INPUT_DOWN_LONG_PRESS:
        case INPUT_MODE_LONG_PRESS:
            // Reserved for future features
            break;

        case INPUT_NONE:
        default:
            break;
    }
}
