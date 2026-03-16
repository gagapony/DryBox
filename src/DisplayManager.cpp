/**
 * @file DisplayManager.cpp
 * @brief OLED display manager for showing system status and messages
 * @date 2026-03-12
 */

#include "DisplayManager.h"
#include "I2CDriver.h"

U8G2_SSD1306_128X64_NONAME_F_HW_I2C DisplayManager::u8g2 = U8G2_SSD1306_128X64_NONAME_F_HW_I2C(U8G2_R0, /* reset=*/ U8X8_PIN_NONE);
bool DisplayManager::initialized = false;

char DisplayManager::line1[DISPLAY_LINE_MAX_LEN] = "";
char DisplayManager::line2[DISPLAY_LINE_MAX_LEN] = "";
char DisplayManager::line3[DISPLAY_LINE_MAX_LEN] = "";
char DisplayManager::line4[DISPLAY_LINE_MAX_LEN] = "";

/**
 * @brief Initialize the display
 */
void DisplayManager::init() {
    if (!initialized) {
        u8g2.begin();
        u8g2.clearBuffer();
        u8g2.setFont(u8g2_font_ncenB08_tr);
        u8g2.drawStr(DISPLAY_LINE_X, DISPLAY_LINE_Y1, "Initializing...");
        u8g2.sendBuffer();
        initialized = true;
    }
}

/**
 * @brief Update display with current system status
 */
void DisplayManager::update(float tempC, float humidity, float targetTemp,
                           uint8_t heatPWM, uint8_t fanPWM, uint16_t fanRPM,
                           bool wifiOK, bool mqttOK, const char* mode, bool featureEnabled, bool isReadonlyMode) {
    // Line 1: Temp: XX.X°C  Hum: XX.X%
    snprintf(line1, sizeof(line1), "Temp: %.1f%cC  Hum: %.1f%%",
             tempC, (char)DEGREE_SYMBOL, humidity);

    // Line 2 & 3: Different layout based on READONLY mode
    if (isReadonlyMode) {
        // READONLY layout
        snprintf(line2, sizeof(line2), "--- READ ONLY ---");
        snprintf(line3, sizeof(line3), "Feature: %s",
                 featureEnabled ? "ON" : "OFF");
    } else {
        // Normal layout
        snprintf(line2, sizeof(line2), "Target: %.0f%cC  Heat: %d%%",
                 targetTemp, (char)DEGREE_SYMBOL, heatPWM);
        snprintf(line3, sizeof(line3), "Fan: %drpm PWM: %d%%", fanRPM, fanPWM);
    }

    // Line 4: WiFi: XX MQTT: XX [MODE] ON/OFF
    snprintf(line4, sizeof(line4), "WiFi: %s MQTT: %s [%s] %s",
             wifiOK ? "OK" : "--", mqttOK ? "OK" : "--", mode,
             featureEnabled ? "ON" : "OFF");

    render();
}

/**
 * @brief Clear the display buffer
 */
void DisplayManager::clear() {
    u8g2.clearBuffer();
    u8g2.sendBuffer();
}

/**
 * @brief Show a two-line message on the display
 */
void DisplayManager::showMessage(const char* line1, const char* line2) {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_ncenB08_tr);
    u8g2.drawStr(DISPLAY_LINE_X, DISPLAY_MSG_Y1, line1);
    if (line2 != nullptr) {
        u8g2.drawStr(DISPLAY_LINE_X, DISPLAY_MSG_Y2, line2);
    }
    u8g2.sendBuffer();
}

/**
 * @brief Render the four status lines to the display
 */
void DisplayManager::render() {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_ncenB08_tr);

    // Line 1
    u8g2.drawStr(DISPLAY_LINE_X, DISPLAY_LINE_Y1, line1);

    // Line 2
    u8g2.drawStr(DISPLAY_LINE_X, DISPLAY_LINE_Y2, line2);

    // Line 3
    u8g2.drawStr(DISPLAY_LINE_X, DISPLAY_LINE_Y3, line3);

    // Line 4
    u8g2.drawStr(DISPLAY_LINE_X, DISPLAY_LINE_Y4, line4);

    u8g2.sendBuffer();
}
