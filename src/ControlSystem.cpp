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
    .mqttConnected = false,
    .modeBeforeReadOnly = MODE_AUTO  // FIX: Added for thread-safe tracking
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
    // FIX: Lock state for initialization
    portENTER_CRITICAL(&stateMutex);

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
    state.modeBeforeReadOnly = MODE_AUTO;  // FIX: Added for thread-safe tracking

    // Reset soft start
    softStartActive = false;

    // FIX: Unlock state after initialization
    portEXIT_CRITICAL(&stateMutex);

    // REMOVED: cooldown state initialization
}

/**
 * @brief Run control cycle (periodic task) - v2.1
 * Reads internal state, computes control outputs, writes back atomically
 */
void ControlSystem::runControlCycle() {
    // 1. Copy current state to local (lock held briefly)
    portENTER_CRITICAL(&stateMutex);
    SystemState localState = state;
    portEXIT_CRITICAL(&stateMutex);

    // 2. Compute control outputs (no lock needed)
    uint8_t desiredPTCPWM = computePTCPWM(localState);
    uint8_t desiredFanPWM = computeFanPWM(localState);

    // 3. Write back atomically (lock held briefly)
    portENTER_CRITICAL(&stateMutex);
    state.ptcPWM = desiredPTCPWM;
    state.fanPWM = desiredFanPWM;
    portEXIT_CRITICAL(&stateMutex);

    // 4. Apply PWM outputs (outside critical section) - FIX: Use local variables
    PWMDriver::setPTCPWM(desiredPTCPWM);
    PWMDriver::setFanPWM(desiredFanPWM);
}

/**
 * @brief Get current system state snapshot (copy-based, thread-safe) - v2.1
 * @return Copy of SystemState
 */
SystemState ControlSystem::getState() {
    portENTER_CRITICAL(&stateMutex);
    SystemState copy = state;
    portEXIT_CRITICAL(&stateMutex);
    return copy;
}

/**
 * @brief Update sensor readings (atomic operation) - v2.1
 * @param temp Temperature reading
 * @param humidity Humidity reading
 */
void ControlSystem::updateSensorReadings(float temp, float humidity) {
    portENTER_CRITICAL(&stateMutex);
    state.currentTemp = temp;
    state.currentHumidity = humidity;
    portEXIT_CRITICAL(&stateMutex);
}

/**
 * @brief Update safety state (atomic operation) - v2.1
 * @param event Last safety event
 * @param locked Safety lock status
 */
void ControlSystem::updateSafetyState(SafetyEvent event, bool locked) {
    portENTER_CRITICAL(&stateMutex);
    state.lastSafetyEvent = event;
    state.safetyLocked = locked;
    portEXIT_CRITICAL(&stateMutex);
}

/**
 * @brief Update network state (atomic operation) - v2.1
 * @param wifi WiFi connection status
 * @param mqtt MQTT connection status
 */
void ControlSystem::updateNetworkState(bool wifi, bool mqtt) {
    portENTER_CRITICAL(&stateMutex);
    state.wifiConnected = wifi;
    state.mqttConnected = mqtt;
    portEXIT_CRITICAL(&stateMutex);
}

/**
 * @brief Get current sensor readings (thread-safe) - v2.1
 * @param temp Output temperature
 * @param humidity Output humidity
 */
void ControlSystem::getSensorReadings(float& temp, float& humidity) const {
    portENTER_CRITICAL(&stateMutex);
    temp = state.currentTemp;
    humidity = state.currentHumidity;
    portEXIT_CRITICAL(&stateMutex);
}

/**
 * @brief Get target humidity - RENAMED from getTargetTemp
 * @return Target humidity in %RH
 */
float ControlSystem::getTargetHumidity() const {
    portENTER_CRITICAL(&stateMutex);
    float value = state.targetHumidity;
    portEXIT_CRITICAL(&stateMutex);
    return value;
}

/**
 * @brief Set target humidity (clamped to valid range) - RENAMED from setTargetTemp
 * @param humidityPct Target humidity in %RH
 */
void ControlSystem::setTargetHumidity(float humidityPct) {
    // FIX: Lock state for write access
    portENTER_CRITICAL(&stateMutex);
    state.targetHumidity = clampTargetHumidity(humidityPct);
    portEXIT_CRITICAL(&stateMutex);
}

/**
 * @brief Get current PTC PWM percentage - RENAMED from getHeaterPWM
 * @return PTC PWM (0-100)
 */
uint8_t ControlSystem::getPTCPWM() const {
    portENTER_CRITICAL(&stateMutex);
    uint8_t value = state.ptcPWM;
    portEXIT_CRITICAL(&stateMutex);
    return value;
}

/**
 * @brief Get current fan PWM percentage
 * @return Fan PWM (0-100)
 */
uint8_t ControlSystem::getFanPWM() const {
    portENTER_CRITICAL(&stateMutex);
    uint8_t value = state.fanPWM;
    portEXIT_CRITICAL(&stateMutex);
    return value;
}

/**
 * @brief Enable or disable PTC heater - RENAMED from enableHeater
 * @param enable true to enable, false to disable
 */
void ControlSystem::enablePTC(bool enable) {
    // FIX: Lock state for write access
    portENTER_CRITICAL(&stateMutex);
    state.ptcEnabled = enable;
    portEXIT_CRITICAL(&stateMutex);
}

/**
 * @brief Check if PTC heater is enabled - RENAMED from isHeaterEnabled
 * @return true if enabled, false otherwise
 */
bool ControlSystem::isPTCEnabled() const {
    portENTER_CRITICAL(&stateMutex);
    bool value = state.ptcEnabled;
    portEXIT_CRITICAL(&stateMutex);
    return value;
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
bool ControlSystem::isSoftStartActive() const {
    return softStartActive;
}

/**
 * @brief Get current operating mode
 * @return Current OperatingMode
 */
OperatingMode ControlSystem::getMode() const {
    portENTER_CRITICAL(&stateMutex);
    OperatingMode mode = state.mode;
    portEXIT_CRITICAL(&stateMutex);
    return mode;
}

/**
 * @brief Set operating mode
 * @param newMode New OperatingMode
 */
void ControlSystem::setMode(OperatingMode newMode) {
    // FIX: Lock state for write access
    portENTER_CRITICAL(&stateMutex);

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

    // FIX: Unlock state after modification
    portEXIT_CRITICAL(&stateMutex);
}

/**
 * @brief Check if feature is enabled
 * @return true if feature enabled
 */
bool ControlSystem::isFeatureEnabled() const {
    portENTER_CRITICAL(&stateMutex);
    bool enabled = state.featureEnabled;
    portEXIT_CRITICAL(&stateMutex);
    return enabled;
}

/**
 * @brief Set feature enabled/disabled - FIX: Thread-safe with inlined mode switch
 * @param enabled true to enable, false to disable
 */
void ControlSystem::setFeatureEnabled(bool enabled) {
    portENTER_CRITICAL(&stateMutex);

    state.featureEnabled = enabled;

    if (enabled) {
        // Feature ON: restore previous mode (if currently READONLY)
        if (state.mode == MODE_READONLY) {
            // FIX: Inline mode switch logic to avoid nested locks
            state.mode = state.modeBeforeReadOnly;

            // Handle mode transition logic (inlined from setMode)
            switch (state.mode) {
                case MODE_LOCK:
                    state.ptcEnabled = false;
                    softStartActive = false;
                    break;

                case MODE_READONLY:
                    state.ptcEnabled = false;
                    softStartActive = false;
                    break;

                case MODE_AUTO:
                case MODE_MANUAL:
                    // Normal modes: no special reset needed
                    break;

                default:
                    state.ptcEnabled = false;
                    softStartActive = false;
                    break;
            }
        }
    } else {
        // Feature OFF: save current mode, force READONLY (unless LOCK)
        state.modeBeforeReadOnly = state.mode;
        if (state.mode != MODE_LOCK) {
            // FIX: Inline mode switch logic to avoid nested locks
            state.mode = MODE_READONLY;

            // Handle mode transition logic (inlined from setMode)
            state.ptcEnabled = false;
            softStartActive = false;
        }
    }

    portEXIT_CRITICAL(&stateMutex);
}

// ============================================================================
// PRIVATE METHODS
// ============================================================================

/**
 * @brief Compute PTC PWM output from state (pure function, no side effects) - v2.1
 * @param state Reference to SystemState
 * @return Desired PTC PWM (0-100)
 */
uint8_t ControlSystem::computePTCPWM(const SystemState& state) {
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
