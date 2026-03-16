#ifndef CONTROLSYSTEM_H
#define CONTROLSYSTEM_H

#include <Arduino.h>
#include "config.h"
#include "PIDController.h"

// ============================================================================
// UNIFIED STATE STRUCTURE (NEW - v2.0)
// ============================================================================

struct SystemState {
    // Sensor readings
    float currentTemp;        // Current temperature (°C)
    float currentHumidity;    // Current humidity (%RH)

    // Control targets (user-adjustable)
    float targetHumidity;     // Target humidity threshold (%RH) - NEW
    float targetTemp;         // Target temperature for PTC (°C) - NEW v2.2
    float tempThreshold;      // Fan temperature threshold (°C) - NEW

    // PTC heater state
    OperatingMode mode;       // Operating mode (AUTO/MANUAL/READONLY) - v2.2: LOCK removed
    uint8_t ptcPWM;          // PTC heater PWM (0-100) - Renamed from heaterPWM
    bool ptcEnabled;         // PTC heater enabled flag - Renamed from heaterEnabled

    // Fan state
    uint8_t fanPWM;          // Fan PWM (0-100)

    // Feature switch
    bool featureEnabled;     // Feature switch state

    // Safety state
    SafetyEvent lastSafetyEvent;  // Last safety event - NEW
    bool safetyLocked;       // Safety lock active flag - NEW

    // Network state
    bool wifiConnected;      // WiFi connection status - NEW
    bool mqttConnected;     // MQTT connection status - NEW

    // Feature switch state tracking - FIX: Thread-safe tracking
    OperatingMode modeBeforeReadOnly;  // Mode before READONLY (for restore)
};

class ControlSystem {
public:
    /**
     * Initialize control system
     */
    static void init();

    /**
     * Run control cycle (call periodically from task)
     * Reads internal state, computes control outputs, writes back atomically
     */
    static void runControlCycle();

    /**
     * Get current system state snapshot (copy-based, thread-safe)
     * @return Copy of SystemState
     */
    static SystemState getState();

    /**
     * Update sensor readings (atomic operation)
     * @param temp Temperature reading
     * @param humidity Humidity reading
     */
    static void updateSensorReadings(float temp, float humidity);

    /**
     * Update safety state (atomic operation)
     * @param event Last safety event
     * @param locked Safety lock status
     */
    static void updateSafetyState(SafetyEvent event, bool locked);

    /**
     * Update network state (atomic operation)
     * @param wifi WiFi connection status
     * @param mqtt MQTT connection status
     */
    static void updateNetworkState(bool wifi, bool mqtt);

    /**
     * Get current sensor readings (thread-safe)
     * @param temp Output temperature
     * @param humidity Output humidity
     */
    static void getSensorReadings(float& temp, float& humidity);

    /**
     * Get target humidity - RENAMED from getTargetTemp
     * @return Target humidity in %RH
     */
    static float getTargetHumidity();

    /**
     * Set target humidity - RENAMED from setTargetTemp
     * @param humidityPct Target humidity in %RH
     */
    static void setTargetHumidity(float humidityPct);

    /**
     * Get target temperature - NEW v2.2
     * @return Target temperature in °C
     */
    static float getTargetTemp();

    /**
     * Set target temperature - NEW v2.2
     * @param tempC Target temperature in °C
     */
    static void setTargetTemp(float tempC);

    /**
     * Get current PTC PWM percentage - RENAMED from getHeaterPWM
     * @return PTC PWM (0-100)
     */
    static uint8_t getPTCPWM();

    /**
     * Get current fan PWM percentage
     * @return Fan PWM (0-100)
     */
    static uint8_t getFanPWM();

    /**
     * Enable or disable PTC heater - RENAMED from enableHeater
     * @param enable true to enable, false to disable
     */
    static void enablePTC(bool enable);

    /**
     * Check if PTC heater is enabled - RENAMED from isHeaterEnabled
     * @return true if enabled, false otherwise
     */
    static bool isPTCEnabled();

    /**
     * Start soft-start sequence
     */
    static void startSoftStart();

    /**
     * Check if soft-start is active
     * @return true if soft-start in progress
     */
    static bool isSoftStartActive();

    /**
     * Get current operating mode
     * @return Current OperatingMode
     */
    static OperatingMode getMode();

    /**
     * Set operating mode
     * @param mode New OperatingMode
     */
    static void setMode(OperatingMode mode);

    /**
     * Check if feature is enabled
     * @return true if feature enabled
     */
    static bool isFeatureEnabled();

    /**
     * Set feature enabled/disabled
     * @param enabled true to enable, false to disable
     */
    static void setFeatureEnabled(bool enabled);

private:
    // Unified state structure (single source of truth) - NEW
    static SystemState state;

    // Mutex for thread-safe state access - FIX: Added concurrent access protection
    static portMUX_TYPE stateMutex;

    // PID controllers - RENAMED and UPDATED
    static PIDController ptcPID;  // Humidity-based PTC PID controller (REPLACED from pid)
    static PIDController fanPID;  // Temperature-based fan PID controller

    // Soft start state
    static unsigned long softStartTime;
    static bool softStartActive;

    // REMOVED: coolDownStartTime, coolDownActive, wasHeating (cooldown logic removed)
    // REMOVED: manualHeaterPWM (replaced by mode-based logic)
    // REMOVED: heaterPWM, fanPWM (now in SystemState)
    // REMOVED: targetTemp, heaterEnabled, mode, featureEnabled (now in SystemState)

    /**
     * Clamp target humidity to valid range - RENAMED from clampTargetTemp
     * @param humidityPct Humidity to clamp
     * @return Clamped humidity
     */
    static float clampTargetHumidity(float humidityPct);

    /**
     * Clamp target temperature to valid range - NEW v2.2
     * @param tempC Temperature to clamp
     * @return Clamped temperature
     */
    static float clampTargetTemp(float tempC);

    /**
     * Compute PTC PWM output from state (pure function, no side effects)
     * @param state Reference to SystemState
     * @return Desired PTC PWM (0-100)
     */
    static uint8_t computePTCPWM(const SystemState& state);

    /**
     * Compute fan PWM output from state (pure function, no side effects)
     * @param state Reference to SystemState
     * @return Desired fan PWM (0-100)
     */
    static uint8_t computeFanPWM(const SystemState& state);
};

#endif // CONTROLSYSTEM_H
