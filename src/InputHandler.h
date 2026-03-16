#ifndef INPUTHANDLER_H
#define INPUTHANDLER_H

#include <Arduino.h>
#include "config.h"
#include "ButtonDriver.h"

enum InputEvent {
    INPUT_NONE = 0,
    INPUT_UP_PRESS,
    INPUT_DOWN_PRESS,
    INPUT_MODE_PRESS,
    INPUT_UP_LONG_PRESS,
    INPUT_DOWN_LONG_PRESS,
    INPUT_MODE_LONG_PRESS
};

class InputHandler {
public:
    /**
     * Initialize input handler
     */
    static void init();

    /**
     * Update input handler (call periodically)
     */
    static void update();

    /**
     * Get latest input event
     * @return InputEvent (INPUT_NONE if no event)
     */
    static InputEvent getEvent();

    /**
     * Clear last event
     */
    static void clearEvent();

    /**
     * Check if there is a pending event
     * @return true if event pending
     */
    static bool hasEvent();

private:
    static InputEvent lastEvent;
    static bool initialized;
};

#endif // INPUTHANDLER_H
