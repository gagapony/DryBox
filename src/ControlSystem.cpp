/**
 * @file ControlSystem.cpp
 * @brief Main control system for temperature regulation and heater/fan management
 * @date 2026-03-12
 */

#include "ControlSystem.h"
#include "PWMDriver.h"

// Static member initialization
PIDController ControlSystem::pid(PID_KP, PID_KI, PID_KD, PID_OUTPUT_MIN, PID_OUTPUT_MAX);
PIDController ControlSystem::fanPID(FAN_PID_KP, FAN_PID_KI, FAN_PID_KD,
                                   FAN_PID_OUTPUT_MIN, FAN_PID_OUTPUT_MAX);
float ControlSystem::targetTemp = TEMP_DEFAULT_C;
bool ControlSystem::heaterEnabled = false;
OperatingMode ControlSystem::mode = MODE_AUTO;
uint8_t ControlSystem::manualHeaterPWM = 0;
bool ControlSystem::featureEnabled = true;
OperatingMode ControlSystem::modeBeforeReadOnly = MODE_AUTO;

unsigned long ControlSystem::softStartTime = 0;
bool ControlSystem::softStartActive = false;

unsigned long ControlSystem::coolDownStartTime = 0;
bool ControlSystem::coolDownActive = false;
bool ControlSystem::wasHeating = false;

uint8_t ControlSystem::heaterPWM = 0;
uint8_t ControlSystem::fanPWM = 0;

/**
 * @brief Initialize the control system
 */
void ControlSystem::init() {
    // PID controllers already initialized in static members
    pid.reset();      // Reset heater PID state
    fanPID.reset();   // Reset fan PID state (NEW)
    targetTemp = TEMP_DEFAULT_C;
    heaterEnabled = false;
    mode = MODE_AUTO;
    manualHeaterPWM = 0;
    featureEnabled = true;
    modeBeforeReadOnly = MODE_AUTO;
    softStartActive = false;
    coolDownActive = false;
    wasHeating = false;
    heaterPWM = 0;
    fanPWM = 0;
}

/**
 * @brief Update control system based on current temperature
 */
void ControlSystem::update(float currentTemp, float targetTemp) {
    uint8_t desiredFanPWM = 0;
    uint8_t desiredHeaterPWM = 0;

    // ====================================================================
    // HEATER CONTROL (使用 switch case - 改进 1)
    // ====================================================================

    switch (mode) {
        case MODE_AUTO:
        case MODE_MANUAL:
            // Normal operation modes
            if (softStartActive) {
                // Soft start: linear ramp from 0 to target over 3 seconds
                unsigned long elapsed = millis() - softStartTime;
                if (elapsed >= SOFT_START_DURATION_MS) {
                    softStartActive = false;
                    if (featureEnabled && isHeaterEnabled()) {
                        if (mode == MODE_AUTO) {
                            desiredHeaterPWM = (uint8_t)pid.compute(targetTemp, currentTemp);
                        } else {
                            desiredHeaterPWM = manualHeaterPWM;
                        }
                    }
                } else {
                    desiredHeaterPWM = (uint8_t)((elapsed * PERCENT_MAX) / SOFT_START_DURATION_MS);
                }
            } else {
                // Normal operation
                if (featureEnabled && isHeaterEnabled()) {
                    if (mode == MODE_AUTO) {
                        desiredHeaterPWM = (uint8_t)pid.compute(targetTemp, currentTemp);
                    } else {
                        desiredHeaterPWM = manualHeaterPWM;
                    }
                }
            }
            break;

        case MODE_LOCK:
        case MODE_READONLY:
            // Safety and read-only modes: heater disabled
            desiredHeaterPWM = 0;
            break;

        default:
            // Unknown mode: safe default - heater disabled
            desiredHeaterPWM = 0;
            break;
    }

    // ====================================================================
    // COOLDOWN STATE MACHINE (由加热状态决定，不由模式决定 - 改进 2)
    // ====================================================================

    // Current heating state
    bool isHeating = (desiredHeaterPWM > 0);

    // Detect transition from heating to not heating
    if (wasHeating && !isHeating) {
        // Heating stopped - start cooldown
        coolDownStartTime = millis();
        coolDownActive = true;
    }

    // Check if cooldown period is over
    if (coolDownActive && (millis() - coolDownStartTime >= FAN_COOLDOWN_DURATION_MS)) {
        coolDownActive = false;
    }

    // Update wasHeating for next cycle
    wasHeating = isHeating;

    // ====================================================================
    // FAN CONTROL LOGIC (使用 PID 控制 - v1.5)
    // ====================================================================

    switch (mode) {
        case MODE_AUTO:
        case MODE_MANUAL:
            // Normal modes
            if (isHeating) {
                // PID control: Higher temperature = Higher fan speed
                // Use currentTemp as input, 0 as setpoint
                uint8_t pidFanPWM = (uint8_t)fanPID.compute(0, currentTemp);

                // Minimum fan speed while heating (safety requirement)
                desiredFanPWM = max((uint8_t)pidFanPWM, (uint8_t)FAN_MIN_PERCENT_WHILE_HEATING);
            } else if (coolDownActive) {
                // Cooldown: Full PID control (adaptive based on temperature)
                desiredFanPWM = (uint8_t)fanPID.compute(0, currentTemp);
            }
            // else: desiredFanPWM = 0 (no heating, no cooldown)
            break;

        case MODE_LOCK:
        case MODE_READONLY:
            // Safety and read-only modes
            // Heater is disabled (desiredHeaterPWM = 0)
            // Cooldown continues if was previously heating
            if (coolDownActive) {
                // Cooldown with PID control (adaptive)
                desiredFanPWM = (uint8_t)fanPID.compute(0, currentTemp);
            } else {
                desiredFanPWM = 0;
            }
            break;

        default:
            // Unknown mode: safe default
            desiredFanPWM = 0;
            break;
    }

    // Apply PWM
    PWMDriver::setHeaterPWM(desiredHeaterPWM);
    PWMDriver::setFanPWM(desiredFanPWM);

    // Store state
    heaterPWM = desiredHeaterPWM;
    fanPWM = desiredFanPWM;
}

/**
 * @brief Get the current target temperature
 */
float ControlSystem::getTargetTemp() {
    return targetTemp;
}

/**
 * @brief Set the target temperature (clamped to valid range)
 */
void ControlSystem::setTargetTemp(float tempC) {
    targetTemp = clampTargetTemp(tempC);
}

/**
 * @brief Get the current heater PWM percentage
 */
uint8_t ControlSystem::getHeaterPWM() {
    return heaterPWM;
}

/**
 * @brief Get the current fan PWM percentage
 */
uint8_t ControlSystem::getFanPWM() {
    return fanPWM;
}

/**
 * @brief Enable or disable the heater
 */
void ControlSystem::enableHeater(bool enable) {
    heaterEnabled = enable;
}

/**
 * @brief Check if heater is enabled
 */
bool ControlSystem::isHeaterEnabled() {
    return heaterEnabled;
}

/**
 * @brief Start soft-start ramp-up sequence
 */
void ControlSystem::startSoftStart() {
    softStartTime = millis();
    softStartActive = true;
    pid.reset();  // Reset PID state for fresh start
}

/**
 * @brief Check if soft-start is active
 */
bool ControlSystem::isSoftStartActive() {
    return softStartActive;
}

/**
 * @brief Get the current operating mode
 */
OperatingMode ControlSystem::getMode() {
    return mode;
}

/**
 * @brief Set the operating mode
 */
void ControlSystem::setMode(OperatingMode newMode) {
    // Handle mode transition logic
    switch (newMode) {
        case MODE_LOCK:
            // Safety lock mode: disable heater and reset soft-start
            enableHeater(false);
            softStartActive = false;
            // Cooldown continues naturally - DO NOT force stop
            break;

        case MODE_READONLY:
            // Read-only mode: disable heater and reset soft-start
            enableHeater(false);
            softStartActive = false;
            // Cooldown continues naturally - DO NOT force stop
            break;

        case MODE_AUTO:
        case MODE_MANUAL:
            // Normal modes: no special reset needed
            // States (soft-start, cooldown) continue naturally
            break;

        default:
            // Unknown mode: treat as LOCK for safety
            enableHeater(false);
            softStartActive = false;
            // Cooldown continues naturally - DO NOT force stop
            break;
    }

    // Update mode
    mode = newMode;
}

/**
 * @brief Check if cooldown period is active
 */
bool ControlSystem::isCooldownActive() {
    return coolDownActive;
}

/**
 * @brief Set manual heater PWM percentage (clamped to 0-100)
 */
void ControlSystem::setManualHeaterPWM(uint8_t percent) {
    if (percent > PERCENT_MAX) percent = PERCENT_MAX;
    manualHeaterPWM = percent;
}

/**
 * @brief Check if feature is enabled
 */
bool ControlSystem::isFeatureEnabled() {
    return featureEnabled;
}

/**
 * @brief Set feature enabled/disabled
 */
void ControlSystem::setFeatureEnabled(bool enabled) {
    featureEnabled = enabled;
    if (enabled) {
        // Feature ON: 恢复之前的模式（如果当前是 READONLY）
        if (mode == MODE_READONLY) {
            setMode(modeBeforeReadOnly);
        }
    } else {
        // Feature OFF: 保存当前模式，强制进入 READONLY（除非 LOCK）
        modeBeforeReadOnly = mode;
        if (mode != MODE_LOCK) {
            setMode(MODE_READONLY);
        }
    }
}

/**
 * @brief Clamp target temperature to valid range
 */
float ControlSystem::clampTargetTemp(float tempC) {
    if (tempC < TEMP_MIN_C) {
        return TEMP_MIN_C;
    } else if (tempC > TEMP_MAX_C) {
        return TEMP_MAX_C;
    }
    return tempC;
}
