#ifndef CONTROLSYSTEM_H
#define CONTROLSYSTEM_H

#include <Arduino.h>
#include "config.h"
#include "PIDController.h"

class ControlSystem {
public:
    /**
     * Initialize control system
     */
    static void init();

    /**
     * Update control system (call periodically from task)
     * @param currentTemp Current temperature reading
     * @param targetTemp Target temperature setpoint
     */
    static void update(float currentTemp, float targetTemp);

    /**
     * Get target temperature
     * @return Target temperature in Celsius
     */
    static float getTargetTemp();

    /**
     * Set target temperature
     * @param tempC Target temperature in Celsius
     */
    static void setTargetTemp(float tempC);

    /**
     * Get current heater PWM percentage
     * @return Heater PWM (0-100)
     */
    static uint8_t getHeaterPWM();

    /**
     * Get current fan PWM percentage
     * @return Fan PWM (0-100)
     */
    static uint8_t getFanPWM();

    /**
     * Enable or disable heater
     * @param enable true to enable, false to disable
     */
    static void enableHeater(bool enable);

    /**
     * Check if heater is enabled
     * @return true if enabled, false otherwise
     */
    static bool isHeaterEnabled();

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
     * Check if fan cooldown is active
     * @return true if cooldown in progress
     */
    static bool isCooldownActive();

    /**
     * Set manual heater PWM (for MANUAL mode)
     * @param percent PWM percentage (0-100)
     */
    static void setManualHeaterPWM(uint8_t percent);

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
    static PIDController pid;          // Heater PID controller
    static PIDController fanPID;       // Fan PID controller (NEW)
    static float targetTemp;
    static bool heaterEnabled;
    static OperatingMode mode;
    static uint8_t manualHeaterPWM;  // For MANUAL mode

    // Feature toggle state
    static bool featureEnabled;
    static OperatingMode modeBeforeReadOnly;

    // Soft start state
    static unsigned long softStartTime;
    static bool softStartActive;

    // Fan cooldown state
    static unsigned long coolDownStartTime;
    static bool coolDownActive;
    static bool wasHeating;

    // PWM state
    static uint8_t heaterPWM;
    static uint8_t fanPWM;

    /**
     * Clamp target temperature to valid range
     * @param tempC Temperature to clamp
     * @return Clamped temperature
     */
    static float clampTargetTemp(float tempC);
};

#endif // CONTROLSYSTEM_H
