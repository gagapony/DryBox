#ifndef BUTTONDRIVER_H
#define BUTTONDRIVER_H

#include <Arduino.h>
#include "config.h"

struct ButtonState {
    bool pressed;          // Current button state (true = pressed)
    bool justPressed;       // True for one cycle after press detected
    bool justReleased;      // True for one cycle after release detected
    unsigned long pressDurationMs;  // Duration of current press in ms
};

class ButtonDriver {
public:
    /**
     * Initialize button GPIO pins with pull-up resistors
     */
    static void init();

    /**
     * Update button states (call periodically)
     */
    static void update();

    /**
     * Get button state for a specific pin
     * @param pin GPIO pin number
     * @return ButtonState structure with current button status
     */
    static ButtonState getButtonState(uint8_t pin);

    /**
     * Check if button was just pressed
     * @param pin GPIO pin number
     * @return true if just pressed, false otherwise
     */
    static bool justPressed(uint8_t pin);

    /**
     * Check if button was just released
     * @param pin GPIO pin number
     * @return true if just released, false otherwise
     */
    static bool justReleased(uint8_t pin);

    /**
     * Get button press duration
     * @param pin GPIO pin number
     * @return Press duration in milliseconds (0 if not pressed)
     */
    static unsigned long getPressDuration(uint8_t pin);

private:
    static bool lastState[NUM_BUTTONS];           // Last debounced state for 3 buttons
    static bool currentState[NUM_BUTTONS];        // Current debounced state
    static bool justPressedFlag[NUM_BUTTONS];      // One-cycle flags
    static bool justReleasedFlag[NUM_BUTTONS];     // One-cycle flags
    static unsigned long lastDebounceTime[NUM_BUTTONS];
    static unsigned long pressStartTime[NUM_BUTTONS];

    /**
     * Debounce button input
     * @param pin GPIO pin number
     */
    static void debounceButton(uint8_t pin);

    /**
     * Get pin index for state arrays
     * @param pin GPIO pin number
     * @return Index (0-2)
     */
    static uint8_t getPinIndex(uint8_t pin);
};

#endif // BUTTONDRIVER_H
