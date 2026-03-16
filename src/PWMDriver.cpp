/**
 * @file PWMDriver.cpp
 * @brief PWM driver for PTC heater and fan control
 * @date 2026-03-16
 * @version 2.0 - Renamed heater → PTC
 */

#include "PWMDriver.h"

// Static member initialization
uint8_t PWMDriver::ptcPWM = 0;  // RENAMED from heaterPWM
uint8_t PWMDriver::fanPWM = 0;
bool PWMDriver::initialized = false;

/**
 * @brief Initialize PWM channels for PTC heater and fan
 */
void PWMDriver::init() {
    if (!initialized) {
        // Initialize PTC heater PWM (GPIO1, 200Hz) - UPDATED constant name
        ledcSetup(0, PWM_FREQ_PTC_HZ, PWM_RESOLUTION_BITS);
        ledcAttachPin(PIN_PTC_PWM, 0);

        // Initialize fan PWM (GPIO2, 500Hz)
        ledcSetup(1, PWM_FREQ_FAN_HZ, PWM_RESOLUTION_BITS);
        ledcAttachPin(PIN_FAN_PWM, 1);

        // Set initial PWM to 0
        ledcWrite(0, 0);
        ledcWrite(1, 0);

        initialized = true;
    }
}

/**
 * @brief Set PTC heater PWM percentage (0-100) - RENAMED from setHeaterPWM
 */
void PWMDriver::setPTCPWM(uint8_t percent) {
    // Clamp percent to 0-100 range
    if (percent > PERCENT_MAX) percent = PERCENT_MAX;

    ptcPWM = percent;
    uint32_t rawValue = percentToRaw(percent);
    ledcWrite(0, rawValue);
}

/**
 * @brief Set fan PWM percentage (0-100)
 */
void PWMDriver::setFanPWM(uint8_t percent) {
    // Clamp percent to 0-100 range
    if (percent > PERCENT_MAX) percent = PERCENT_MAX;

    fanPWM = percent;
    uint32_t rawValue = percentToRaw(percent);
    ledcWrite(1, rawValue);
}

/**
 * @brief Get current PTC heater PWM percentage - RENAMED from getHeaterPWM
 */
uint8_t PWMDriver::getPTCPWM() {
    return ptcPWM;
}

/**
 * @brief Get current fan PWM percentage
 */
uint8_t PWMDriver::getFanPWM() {
    return fanPWM;
}

/**
 * @brief Convert percentage to raw PWM value
 */
uint32_t PWMDriver::percentToRaw(uint8_t percent) {
    return (percent * PWM_MAX_VALUE) / PERCENT_MAX;
}
