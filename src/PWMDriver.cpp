/**
 * @file PWMDriver.cpp
 * @brief PWM driver for heater and fan control
 * @date 2026-03-12
 */

#include "PWMDriver.h"

uint8_t PWMDriver::heaterPWM = 0;
uint8_t PWMDriver::fanPWM = 0;
bool PWMDriver::initialized = false;

/**
 * @brief Initialize PWM channels for heater and fan
 */
void PWMDriver::init() {
    if (!initialized) {
        // Initialize heater PWM (GPIO1, 200Hz)
        ledcSetup(0, PWM_FREQ_HEATER_HZ, PWM_RESOLUTION_BITS);
        ledcAttachPin(PIN_HEATER_PWM, 0);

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
 * @brief Set heater PWM percentage (0-100)
 */
void PWMDriver::setHeaterPWM(uint8_t percent) {
    // Clamp percent to 0-100 range
    if (percent > PERCENT_MAX) percent = PERCENT_MAX;

    heaterPWM = percent;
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
 * @brief Get current heater PWM percentage
 */
uint8_t PWMDriver::getHeaterPWM() {
    return heaterPWM;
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
