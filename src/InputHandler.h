#ifndef INPUTHANDLER_H
#define INPUTHANDLER_H

#include <Arduino.h>
#include "config.h"
#include "ButtonDriver.h"

// REMOVED: Duplicate InputEvent enum definition - now using definition from config.h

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

    /**
     * Process input event directly (NEW - v3.2)
     * Simplified: UP/DOWN adjust temperature only in MANUAL mode
     * @param event Input event to process
     */
    static void processEvent(InputEvent event);

private:
    static InputEvent lastEvent;
    static bool initialized;
};

#endif // INPUTHANDLER_H
