#ifndef DISPLAYMANAGER_H
#define DISPLAYMANAGER_H

#include <Arduino.h>
#include <U8g2lib.h>
#include "config.h"

// Forward declaration
struct SystemState;

class DisplayManager {
public:
    /**
     * Initialize OLED display
     */
    static void init();

    /**
     * Update display with current system state (UPDATED - v2.1)
     * @param state Reference to unified SystemState structure
     * @param mode Operating mode name string
     */
    static void update(const SystemState& state, const char* mode);

    /**
     * Clear display
     */
    static void clear();

    /**
     * Show message on display (for alerts/errors)
     * @param line1 First line text
     * @param line2 Second line text (optional)
     */
    static void showMessage(const char* line1, const char* line2 = nullptr);

private:
    static U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2;
    static bool initialized;
    static char line1[DISPLAY_LINE_MAX_LEN];
    static char line2[DISPLAY_LINE_MAX_LEN];
    static char line3[DISPLAY_LINE_MAX_LEN];
    static char line4[DISPLAY_LINE_MAX_LEN];

    /**
     * Render display
     */
    static void render();
};

#endif // DISPLAYMANAGER_H
