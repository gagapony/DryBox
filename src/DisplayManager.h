#ifndef DISPLAYMANAGER_H
#define DISPLAYMANAGER_H

#include <Arduino.h>
#include <U8g2lib.h>
#include "config.h"

class DisplayManager {
public:
    /**
     * Initialize OLED display
     */
    static void init();

    /**
     * Update display with current system state (UPDATED - v2.0)
     * @param tempC Current temperature in Celsius
     * @param humidity Current humidity in percentage
     * @param targetHumidity Target humidity in %RH (NEW - v2.0)
     * @param ptcPWM PTC heater PWM percentage (0-100) (RENAMED from heatPWM)
     * @param fanPWM Fan PWM percentage (0-100)
     * @param fanRPM Fan speed in RPM (optional, can be 0)
     * @param wifiOK WiFi connection status
     * @param mqttOK MQTT connection status
     * @param mode Operating mode name string
     * @param featureEnabled Feature toggle status
     * @param isReadonlyMode True if in READONLY mode
     */
    static void update(float tempC, float humidity, float targetHumidity,
                      uint8_t ptcPWM, uint8_t fanPWM, uint16_t fanRPM,
                      bool wifiOK, bool mqttOK, const char* mode, bool featureEnabled, bool isReadonlyMode);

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
