/**
 * @file DisplayManager.cpp
 * @brief OLED display manager for showing system status and messages
 * @date 2026-03-16
 * @version 2.0 - Updated for humidity-based control
 */

#include "DisplayManager.h"
#include "ControlSystem.h"
#include "I2CDriver.h"

U8G2_SSD1306_128X64_NONAME_F_HW_I2C DisplayManager::u8g2 = U8G2_SSD1306_128X64_NONAME_F_HW_I2C(U8G2_R0, U8X8_PIN_NONE,PIN_I2C_SCL,PIN_I2C_SDA);
bool DisplayManager::initialized = false;

char DisplayManager::line1[DISPLAY_LINE_MAX_LEN] = "";
char DisplayManager::line2[DISPLAY_LINE_MAX_LEN] = "";
char DisplayManager::line3[DISPLAY_LINE_MAX_LEN] = "";
char DisplayManager::line4[DISPLAY_LINE_MAX_LEN] = "";

/**
 * @brief Initialize display
 */
void DisplayManager::init() {
    if (!initialized) {
        u8g2.begin();
        u8g2.clearBuffer();
        u8g2.setBusClock(I2C_FREQ_HZ);
        u8g2.setFont(u8g2_font_ncenB08_tr);
        u8g2.drawStr(DISPLAY_LINE_X, DISPLAY_LINE_Y1, "Initializing...");
        u8g2.sendBuffer();
        initialized = true;
    }
}

/**
 * @brief Update display with current system status (UPDATED - v2.1)
 */
void DisplayManager::update(const SystemState& state, const char* mode) {
    // Line 1: Temp: XX.X°C  Hum: XX.X%
    snprintf(line1, sizeof(line1), "Temp: %.1f%cC  Hum: %.1f%%",
             state.currentTemp, (char)DEGREE_SYMBOL, state.currentHumidity);

    // Line 2 & 3: Different layout based on READONLY mode (UPDATED - v2.0)
    if (state.mode == MODE_READONLY) {
        // READONLY layout
        snprintf(line2, sizeof(line2), "--- READ ONLY ---");
        snprintf(line3, sizeof(line3), "PTC: %s  Fan: %s",
                 (state.ptcPWM > 0) ? "ON" : "OFF",
                 (state.fanPWM > 0) ? "ON" : "OFF");
    } else {
        // Normal layout (UPDATED - v2.0: shows target humidity and PTC PWM)
        snprintf(line2, sizeof(line2), "Target: %.0f%%RH PTC: %d%%",
                 state.targetHumidity, state.ptcPWM);
        snprintf(line3, sizeof(line3), "Fan: %d%%  Thresh: %.0f%cC",
                 state.fanPWM, TEMP_THRESHOLD_C, (char)DEGREE_SYMBOL);
    }

    // Line 4: WiFi: XX MQTT: XX [MODE]
    snprintf(line4, sizeof(line4), "WiFi: %s MQTT: %s [%s]",
             state.wifiConnected ? "OK" : "--",
             state.mqttConnected ? "OK" : "--", mode);

    render();
}

/**
 * @brief Clear display buffer
 */
void DisplayManager::clear() {
    u8g2.clearBuffer();
    u8g2.sendBuffer();
}

/**
 * @brief Show a two-line message on display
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
 * @brief Render four status lines to display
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
