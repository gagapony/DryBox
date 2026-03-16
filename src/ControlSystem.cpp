/**
 * @file ControlSystem.cpp
 * @brief Main control system for humidity-based PTC regulation and fan management
 * @date 2026-03-16
 * @version 2.0 - Major redesign: Humidity-based control, unified state management
 */

#include "ControlSystem.h"
#include "PWMDriver.h"

// ============================================================================
// STATIC MEMBER INITIALIZATION
// ============================================================================

// Unified state structure (single source of truth) - NEW
SystemState ControlSystem::state = {
    .currentTemp = 0.0f,
    .currentHumidity = 0.0f,
    .targetHumidity = HUMIDITY_DEFAULT_PCT,
    .tempThreshold = TEMP_THRESHOLD_C,
    .mode = MODE_AUTO,
    .ptcPWM = 0,
    .ptcEnabled = false,
    .fanPWM = 0,
    .featureEnabled = true,
    .lastSafetyEvent = SAFETY_NONE,
    .safetyLocked = false,
    .wifiConnected = false,
    .mqttConnected = false
};

// PID controllers (UPDATED - v2.0)
PIDController ControlSystem::ptcPID(PTC_PID_KP, PTC_PID_KI, PTC_PID_KD,
                                     PTC_PID_OUTPUT_MIN, PTC_PID_OUTPUT_MAX);
PIDController ControlSystem::fanPID(FAN_PID_KP, FAN_PID_KI, FAN_PID_KD,
                                   FAN_PID_OUTPUT_MIN, FAN_PID_OUTPUT_MAX);

// Soft start state
unsigned long ControlSystem::softStartTime = 0;
bool ControlSystem::softStartActive = false;

// REMOVED: coolDownStartTime, coolDownActive, wasHeating (cooldown logic removed)
// REMOVED: manualHeaterPWM, heaterPWM, fanPWM, targetTemp, heaterEnabled, mode, featureEnabled
//          (now in SystemState)

// ============================================================================
// PUBLIC METHODS
// ============================================================================

/**
 * @brief Initialize the control system
 */
void ControlSystem::init() {
    // Reset PID controllers
    ptcPID.reset();
    fanPID.reset();

    // Initialize SystemState with defaults
    state.currentTemp = 0.0f;
    state.currentHumidity = 0.0f;
    state.targetHumidity = HUMIDITY_DEFAULT_PCT;
    state.tempThreshold = TEMP_THRESHOLD_C;
    state.mode = MODE_AUTO;
    state.ptcPWM = 0;
    state.ptcEnabled = false;
    state.fanPWM = 0;
    state.featureEnabled = true;
    state.lastSafetyEvent = SAFETY_NONE;
    state.safetyLocked = false;
    state.wifiConnected = false;
    state.mqttConnected = false;

    // Reset soft start
    softStartActive = false;

    // REMOVED: cooldown state initialization
}

/**
 * @brief Update control system based on current state (NEW - v2.0)
 * @param state Reference to unified SystemState structure
 */
void ControlSystem::update(SystemState& state) {
    // PTC control logic (mode-based, humidity PID)
    updatePTCControl(state);

    // Fan control logic (safety interlocks + temperature threshold PID)
    updateFanControl(state);

    // Apply PWM outputs (from SystemState)
    PWMDriver::setPTCPWM(state.ptcPWM);
    PWMDriver::setFanPWM(state.fanPWM);
}

/**
 * @brief Get current system state (read-only reference) - NEW
 * @return Reference to SystemState
 */
const SystemState& ControlSystem::getState() {
    return state;
}

/**
 * @brief Get target humidity - RENAMED from getTargetTemp
 * @return Target humidity in %RH
 */
float ControlSystem::getTargetHumidity() {
    return state.targetHumidity;
}

/**
 * @brief Set target humidity (clamped to valid range) - RENAMED from setTargetTemp
 * @param humidityPct Target humidity in %RH
 */
void ControlSystem::setTargetHumidity(float humidityPct) {
    state.targetHumidity = clampTargetHumidity(humidityPct);
}

/**
 * @brief Get current PTC PWM percentage - RENAMED from getHeaterPWM
 * @return PTC PWM (0-100)
 */
uint8_t ControlSystem::getPTCPWM() {
    return state.ptcPWM;
}

/**
 * @brief Get current fan PWM percentage
 * @return Fan PWM (0-100)
 */
uint8_t ControlSystem::getFanPWM() {
    return state.fanPWM;
}

/**
 * @brief Enable or disable PTC heater - RENAMED from enableHeater
 * @param enable true to enable, false to disable
 */
void ControlSystem::enablePTC(bool enable) {
    state.ptcEnabled = enable;
}

/**
 * @brief Check if PTC heater is enabled - RENAMED from isHeaterEnabled
 * @return true if enabled, false otherwise
 */
bool ControlSystem::isPTCEnabled() {
    return state.ptcEnabled;
}

/**
 * @brief Start soft-start ramp-up sequence
 */
void ControlSystem::startSoftStart() {
    softStartTime = millis();
    softStartActive = true;
    ptcPID.reset();  // Reset PID state for fresh start
}

/**
 * @brief Check if soft-start is active
 * @return true if soft-start in progress
 */
bool ControlSystem::isSoftStartActive() {
    return softStartActive;
}

/**
 * @brief Get current operating mode
 * @return Current OperatingMode
 */
OperatingMode ControlSystem::getMode() {
    return state.mode;
}

/**
 * @brief Set operating mode
 * @param newMode New OperatingMode
 */
void ControlSystem::setMode(OperatingMode newMode) {
    // Handle mode transition logic
    switch (newMode) {
        case MODE_LOCK:
            // Safety lock mode: disable PTC and reset soft-start
            state.ptcEnabled = false;
            softStartActive = false;
            // Cooldown logic removed - fan controlled by temperature threshold
            break;

        case MODE_READONLY:
            // Read-only mode: disable PTC and reset soft-start
            state.ptcEnabled = false;
            softStartActive = false;
            // Cooldown logic removed - fan controlled by temperature threshold
            break;

        case MODE_AUTO:
        case MODE_MANUAL:
            // Normal modes: no special reset needed
            // States (soft-start) continue naturally
            break;

        default:
            // Unknown mode: treat as LOCK for safety
            state.ptcEnabled = false;
            softStartActive = false;
            break;
    }

    // Update mode
    state.mode = newMode;
}

/**
 * @brief Check if feature is enabled
 * @return true if feature enabled
 */
bool ControlSystem::isFeatureEnabled() {
    return state.featureEnabled;
}

/**
 * @brief Set feature enabled/disabled
 * @param enabled true to enable, false to disable
 */
void ControlSystem::setFeatureEnabled(bool enabled) {
    state.featureEnabled = enabled;
    static OperatingMode modeBeforeReadOnly = MODE_AUTO;  // Local static for tracking

    if (enabled) {
        // Feature ON: restore previous mode (if currently READONLY)
        if (state.mode == MODE_READONLY) {
            setMode(modeBeforeReadOnly);
        }
    } else {
        // Feature OFF: save current mode, force READONLY (unless LOCK)
        modeBeforeReadOnly = state.mode;
        if (state.mode != MODE_LOCK) {
            setMode(MODE_READONLY);
        }
    }
}

// ============================================================================
// PRIVATE METHODS
// ============================================================================

/**
 * @brief PTC control logic (mode-based, humidity PID) - NEW - v2.0
 * @param state Reference to SystemState
 */
void ControlSystem::updatePTCControl(SystemState& state) {
    uint8_t desiredPTCPWM = 0;

    switch (state.mode) {
        case MODE_AUTO:
            // Humidity-based PID control
            if (state.featureEnabled && state.ptcEnabled) {
                if (softStartActive) {
                    // Soft start: linear ramp from 0 to PID output over 3 seconds
                    unsigned long elapsed = millis() - softStartTime;
                    if (elapsed >= SOFT_START_DURATION_MS) {
                        softStartActive = false;
                        // Normal PID control based on humidity
                        float humidityError = state.targetHumidity - state.currentHumidity;
                        desiredPTCPWM = (uint8_t)ptcPID.compute(humidityError, 0);
                    } else {
                        // Linear ramp during soft start
                        desiredPTCPWM = (uint8_t)((elapsed * PERCENT_MAX) / SOFT_START_DURATION_MS);
                    }
                } else {
                    // Normal PID control based on humidity
                    float humidityError = state.targetHumidity - state.currentHumidity;
                    desiredPTCPWM = (uint8_t)ptcPID.compute(humidityError, 0);
                }
            } else {
                // Feature disabled or PTC not enabled
                desiredPTCPWM = 0;
            }
            break;

        case MODE_MANUAL:
            // ON/OFF control
            if (state.featureEnabled && state.ptcEnabled) {
                desiredPTCPWM = PERCENT_MAX;  // 100% when ON
            } else {
                desiredPTCPWM = 0;  // OFF
            }
            break;

        case MODE_LOCK: {
            // Always ON (controlled by PID)
            float humidityError = state.targetHumidity - state.currentHumidity;
            desiredPTCPWM = (uint8_t)ptcPID.compute(humidityError, 0);
            break;
        }

        case MODE_READONLY:
            // Always OFF
            desiredPTCPWM = 0;
            break;

        default:
            // Unknown mode: safe default - PTC disabled
            desiredPTCPWM = 0;
            break;
    }

    // Update SystemState directly (single source of truth)
    state.ptcPWM = desiredPTCPWM;
}

/**
 * @brief Fan control logic (safety interlocks + temperature threshold PID) - NEW - v2.0
 * @param state Reference to SystemState
 */
void ControlSystem::updateFanControl(SystemState& state) {
    uint8_t desiredFanPWM = 0;

    // ====================================================================
    // SAFETY CHECK 1: Temperature threshold interlock (NEW - v2.0)
    // ====================================================================
    if (state.currentTemp > state.tempThreshold) {
        // Fan must run when temperature > threshold
        float tempError = state.currentTemp - state.tempThreshold;
        desiredFanPWM = (uint8_t)fanPID.compute(tempError, 0);
        // Apply minimum for threshold interlock
        if (desiredFanPWM < FAN_MIN_PERCENT_TEMP_THRESHOLD) {
            desiredFanPWM = FAN_MIN_PERCENT_TEMP_THRESHOLD;
        }
    }
    // ====================================================================
    // SAFETY CHECK 2: PTC-Fan interlock (MANDATORY)
    // ====================================================================
    else if (state.ptcPWM > 0) {
        // Fan must run when PTC is heating
        float tempError = state.currentTemp;  // Higher temp = higher fan
        desiredFanPWM = (uint8_t)fanPID.compute(tempError, 0);
        // Apply minimum for PTC interlock
        if (desiredFanPWM < FAN_MIN_PERCENT_PTC_ACTIVE) {
            desiredFanPWM = FAN_MIN_PERCENT_PTC_ACTIVE;
        }
    }
    // ====================================================================
    // NORMAL OPERATION: Fan off
    // ====================================================================
    else {
        desiredFanPWM = 0;
    }

    // Update SystemState directly (single source of truth)
    state.fanPWM = desiredFanPWM;
}

/**
 * @brief Clamp target humidity to valid range - RENAMED from clampTargetTemp
 * @param humidityPct Humidity to clamp
 * @return Clamped humidity
 */
float ControlSystem::clampTargetHumidity(float humidityPct) {
    if (humidityPct < HUMIDITY_MIN_PCT) {
        return HUMIDITY_MIN_PCT;
    } else if (humidityPct > HUMIDITY_MAX_PCT) {
        return HUMIDITY_MAX_PCT;
    }
    return humidityPct;
}
