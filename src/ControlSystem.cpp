/**
 * @file ControlSystem.cpp
 * @brief Main control system for humidity-based PTC regulation and fan management
 * @date 2026-03-16
 * @version 3.2 - Simplified: Unified lock scope in getState/setState only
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
    .targetTemp = TEMP_TARGET_DEFAULT_C,  // NEW v2.2
    .tempThreshold = TEMP_THRESHOLD_C,
    .mode = MODE_AUTO,
    .ptcPWM = 0,
    .ptcEnabled = false,
    .fanPWM = 0,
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

// Mutex for thread-safe state access - FIX: Added concurrent access protection
portMUX_TYPE ControlSystem::stateMutex = portMUX_INITIALIZER_UNLOCKED;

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

    // Initialize SystemState with defaults (v3.2: no lock needed during init)
    state.currentTemp = 0.0f;
    state.currentHumidity = 0.0f;
    state.targetHumidity = HUMIDITY_DEFAULT_PCT;
    state.targetTemp = TEMP_TARGET_DEFAULT_C;  // v2.2
    state.tempThreshold = TEMP_THRESHOLD_C;
    state.mode = MODE_AUTO;
    state.ptcPWM = 0;
    state.ptcEnabled = false;
    state.fanPWM = 0;
    state.wifiConnected = false;
    state.mqttConnected = false;

    // Reset soft start
    softStartActive = false;
}

/**
 * @brief Run control cycle (periodic task) - v3.2 simplified
 * Reads internal state, computes control outputs, writes back atomically
 */
void ControlSystem::runControlCycle() {
    // 1. Copy current state to local (lock held briefly)
    SystemState localState = getState();

    // 2. Compute control outputs (no lock needed)
    uint8_t desiredPTCPWM = computePTCPWM(localState);
    uint8_t desiredFanPWM = computeFanPWM(localState);

    // 3. Write back atomically (lock held briefly)
    localState.ptcPWM = desiredPTCPWM;
    localState.fanPWM = desiredFanPWM;
    setState(localState);

    // 4. Apply PWM outputs (outside critical section)
    PWMDriver::setPTCPWM(desiredPTCPWM);
    PWMDriver::setFanPWM(desiredFanPWM);
}

/**
 * @brief Get current system state snapshot (copy-based, thread-safe) - v3.2
 * @return Copy of SystemState
 */
SystemState ControlSystem::getState() {
    portENTER_CRITICAL(&stateMutex);
    SystemState copy = state;
    portEXIT_CRITICAL(&stateMutex);
    return copy;
}

/**
 * @brief Set system state atomically (NEW - v3.2 for unified locking)
 * @param newState New SystemState to set
 */
void ControlSystem::setState(const SystemState& newState) {
    portENTER_CRITICAL(&stateMutex);
    state = newState;
    portEXIT_CRITICAL(&stateMutex);
}

/**
 * @brief Update sensor readings (simplified - v3.2: no lock)
 * @param temp Temperature reading
 * @param humidity Humidity reading
 */
void ControlSystem::updateSensorReadings(float temp, float humidity) {
    state.currentTemp = temp;
    state.currentHumidity = humidity;
}

/**
 * @brief Update network state (simplified - v3.2: no lock)
 * @param wifi WiFi connection status
 * @param mqtt MQTT connection status
 */
void ControlSystem::updateNetworkState(bool wifi, bool mqtt) {
    state.wifiConnected = wifi;
    state.mqttConnected = mqtt;
}

/**
 * @brief Get current sensor readings (simplified - v3.2: no lock)
 * @param temp Output temperature
 * @param humidity Output humidity
 */
void ControlSystem::getSensorReadings(float& temp, float& humidity) {
    temp = state.currentTemp;
    humidity = state.currentHumidity;
}

/**
 * @brief Get target humidity - v3.2: no lock
 * @return Target humidity in %RH
 */
float ControlSystem::getTargetHumidity() {
    return state.targetHumidity;
}

/**
 * @brief Set target humidity (clamped to valid range) - v3.2: no lock
 * @param humidityPct Target humidity in %RH
 */
void ControlSystem::setTargetHumidity(float humidityPct) {
    state.targetHumidity = clampTargetHumidity(humidityPct);
}

/**
 * @brief Get target temperature - v3.2: no lock
 * @return Target temperature in °C
 */
float ControlSystem::getTargetTemp() {
    return state.targetTemp;
}

/**
 * @brief Set target temperature (clamped to valid range) - v3.2: no lock
 * @param tempC Target temperature in °C
 */
void ControlSystem::setTargetTemp(float tempC) {
    state.targetTemp = clampTargetTemp(tempC);
}

/**
 * @brief Get current PTC PWM percentage - v3.2: no lock
 * @return PTC PWM (0-100)
 */
uint8_t ControlSystem::getPTCPWM() {
    return state.ptcPWM;
}

/**
 * @brief Get current fan PWM percentage - v3.2: no lock
 * @return Fan PWM (0-100)
 */
uint8_t ControlSystem::getFanPWM() {
    return state.fanPWM;
}

/**
 * @brief Enable or disable PTC heater - v3.2: no lock
 * @param enable true to enable, false to disable
 */
void ControlSystem::enablePTC(bool enable) {
    state.ptcEnabled = enable;
}

/**
 * @brief Check if PTC heater is enabled - v3.2: no lock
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
 * @brief Get current operating mode - v3.2: no lock
 * @return Current OperatingMode
 */
OperatingMode ControlSystem::getMode() {
    return state.mode;
}

/**
 * @brief Set operating mode - v3.2 simplified: no lock
 * @param newMode New OperatingMode
 */
void ControlSystem::setMode(OperatingMode newMode) {
    // Handle mode transition logic (v2.2: LOCK mode removed)
    switch (newMode) {
        case MODE_READONLY:
            // Read-only mode: disable PTC and reset soft-start
            state.ptcEnabled = false;
            softStartActive = false;
            break;

        case MODE_AUTO:
        case MODE_MANUAL:
            // Normal modes: no special reset needed
            // States (soft-start) continue naturally
            break;

        default:
            // Unknown mode: safe default - disable PTC
            state.ptcEnabled = false;
            softStartActive = false;
            break;
    }

    // Update mode
    state.mode = newMode;
}

// ============================================================================
// PRIVATE METHODS
// ============================================================================

/**
 * @brief Compute PTC PWM output from state (pure function, no side effects) - v2.2
 * @param state Reference to SystemState
 * @return Desired PTC PWM (0-100)
 */
uint8_t ControlSystem::computePTCPWM(const SystemState& state) {
    uint8_t desiredPTCPWM = 0;

    switch (state.mode) {
        case MODE_AUTO:
            // v2.2: Temperature-based PID control with humidity threshold
            if (state.currentHumidity > state.targetHumidity) {
                // Humidity above threshold: control to targetTemp
                float tempError = state.targetTemp - state.currentTemp;
                if (softStartActive) {
                    // Soft start: linear ramp from 0 to PID output
                    unsigned long elapsed = millis() - softStartTime;
                    if (elapsed >= SOFT_START_DURATION_MS) {
                        softStartActive = false;
                        desiredPTCPWM = (uint8_t)ptcPID.compute(tempError, 0);
                    } else {
                        desiredPTCPWM = (uint8_t)((elapsed * PERCENT_MAX) / SOFT_START_DURATION_MS);
                    }
                } else {
                    // Normal PID control based on temperature
                    desiredPTCPWM = (uint8_t)ptcPID.compute(tempError, 0);
                }
            } else {
                // Humidity below threshold: PTC off
                desiredPTCPWM = 0;
            }
            break;

        case MODE_MANUAL:
            // ON/OFF control (based on ptcEnabled flag)
            if (state.ptcEnabled) {
                desiredPTCPWM = PERCENT_MAX;  // 100% when ON
            } else {
                desiredPTCPWM = 0;  // OFF
            }
            break;

        case MODE_READONLY:
            // Always OFF
            desiredPTCPWM = 0;
            break;

        default:
            // Unknown mode: safe default - PTC disabled
            desiredPTCPWM = 0;
            break;
    }

    return desiredPTCPWM;
}

/**
 * @brief Compute fan PWM output from state (pure function, no side effects) - v2.1
 * @param state Reference to SystemState
 * @return Desired fan PWM (0-100)
 */
uint8_t ControlSystem::computeFanPWM(const SystemState& state) {
    uint8_t desiredFanPWM = 0;

    // ====================================================================
    // SAFETY CHECK 1: Temperature threshold interlock (v2.0)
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

    return desiredFanPWM;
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

/**
 * @brief Clamp target temperature to valid range - NEW v2.2
 * @param tempC Temperature to clamp
 * @return Clamped temperature
 */
float ControlSystem::clampTargetTemp(float tempC) {
    if (tempC < TEMP_TARGET_MIN_C) {
        return TEMP_TARGET_MIN_C;
    } else if (tempC > TEMP_TARGET_MAX_C) {
        return TEMP_TARGET_MAX_C;
    }
    return tempC;
}
