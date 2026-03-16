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
    float tempThreshold;      // Fan temperature threshold (°C) - NEW

    // PTC heater state
    OperatingMode mode;       // Operating mode (AUTO/MANUAL/LOCK/READONLY)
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
};

class ControlSystem {
public:
    /**
     * Initialize control system
     */
    static void init();

    /**
     * Update control system (call periodically from task)
     * @param state Reference to unified SystemState structure - NEW
     */
    static void update(SystemState& state);

    /**
     * Get current system state (read-only reference)
     * @return Reference to SystemState - NEW
     */
    static const SystemState& getState();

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
     * PTC control logic (mode-based) - NEW - v2.0
     * @param state Reference to SystemState
     */
    static void updatePTCControl(SystemState& state);

    /**
     * Fan control logic (safety interlocks + PID) - NEW - v2.0
     * @param state Reference to SystemState
     */
    static void updateFanControl(SystemState& state);
};

#endif // CONTROLSYSTEM_H
