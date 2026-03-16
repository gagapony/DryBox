/**
 * @file SafetyGuard.cpp
 * @brief Safety monitoring system for temperature, sensor, and operational safety
 * @date 2026-03-16
 * @version 2.0 - Updated for unified SystemState
 */

#include "SafetyGuard.h"
#include "ControlSystem.h"
#include "PWMDriver.h"
#include "SHT30Driver.h"
#include <math.h>

// External log function (defined in main.cpp)
extern void log(const char* format, ...);

// Static member initialization
bool SafetyGuard::locked = false;
SafetyEvent SafetyGuard::lastEvent = SAFETY_NONE;
unsigned long SafetyGuard::lockTime = 0;
int SafetyGuard::sensorFailureCount = 0;
int SafetyGuard::outOfRangeCount = 0;
unsigned long SafetyGuard::lastRecoveryAttempt = 0;
unsigned long SafetyGuard::heatingStartTime = 0;
float SafetyGuard::tempAtHeatingStart = 0.0f;
OperatingMode SafetyGuard::modeBeforeLock = MODE_AUTO;
int SafetyGuard::stableReads = 0;

/**
 * @brief Initialize the safety guard
 */
void SafetyGuard::init() {
    locked = false;
    lastEvent = SAFETY_NONE;
    lockTime = 0;
    sensorFailureCount = 0;
    outOfRangeCount = 0;
    lastRecoveryAttempt = 0;
    heatingStartTime = 0;
    tempAtHeatingStart = 0.0f;
    modeBeforeLock = MODE_AUTO;
    stableReads = 0;
}

/**
 * @brief Perform all safety checks (UPDATED - v2.0)
 */
void SafetyGuard::check(const SystemState& state, bool sensorOK) {
    float currentTemp = state.currentTemp;
    float humidity = state.currentHumidity;

    // Track heating state from SystemState (v2.0 - removed external notifyHeatingStart/Stop)
    bool isHeating = (state.ptcPWM > 0);
    static bool wasHeating = false;

    if (isHeating && !wasHeating) {
        // Heating just started - record initial temp for rise test
        heatingStartTime = millis();
        tempAtHeatingStart = currentTemp;
    } else if (!isHeating && wasHeating) {
        // Heating just stopped - reset rise test to prevent false lock during cooling
        heatingStartTime = 0;
        tempAtHeatingStart = 0.0f;
    }
    wasHeating = isHeating;

    // Check out of range first
    bool outOfRange = (currentTemp < TEMP_VALID_MIN_C ||
                       currentTemp > TEMP_VALID_MAX_C ||
                       humidity < TEMP_VALID_HUMIDITY_MIN_PCT ||
                       humidity > TEMP_VALID_HUMIDITY_MAX_PCT);

    if (outOfRange) {
        outOfRangeCount++;
        if (outOfRangeCount >= SENSOR_OUT_OF_RANGE_THRESHOLD) {
            triggerLock(SAFETY_OUT_OF_RANGE);
        }
        return;  // Skip other checks if out of range
    } else {
        outOfRangeCount = 0;
    }

    // Check sensor failure
    if (!sensorOK) {
        sensorFailureCount++;
        if (sensorFailureCount >= SENSOR_FAILURE_THRESHOLD) {
            triggerLock(SAFETY_SENSOR_FAILURE);
        }

        // Recovery attempt logic
        unsigned long now = millis();
        if (now - lastRecoveryAttempt >= SENSOR_RECOVERY_INTERVAL_MS) {
            lastRecoveryAttempt = now;
            // Attempt recovery - reinitialize sensor
            SHT30Driver::reinit();
        }
        return;
    } else {
        sensorFailureCount = 0;
    }

    // Check overtemp
    if (currentTemp > TEMP_CRITICAL_C) {
        triggerLock(SAFETY_OVERTEMP);
        return;
    }

    // Check temp rise (only if heating and not locked)
    // Note: heatingStartTime is reset when heating stops to prevent false locks during cooling
    if (heatingStartTime > 0 && !locked) {
        unsigned long elapsed = millis() - heatingStartTime;
        if (elapsed >= TEMP_RISE_TEST_DURATION_MS) {
            float rise = currentTemp - tempAtHeatingStart;
            if (rise < TEMP_RISE_MIN_C) {
                triggerLock(SAFETY_TEMP_RISE_FAILURE);
                log("Temp rise test failed: only %.1f°C rise in %d min",
                    rise, TEMP_RISE_TEST_DURATION_MS / 60000);
            } else {
                log("Temp rise test passed: %.1f°C rise in %d min",
                    rise, TEMP_RISE_TEST_DURATION_MS / 60000);
            }
            heatingStartTime = 0;  // Test complete
        }
    }

    // Auto-unlock if sensor recovers (for sensor failure only)
    if (locked && sensorOK && lastEvent == SAFETY_SENSOR_FAILURE) {
        stableReads++;
        if (stableReads >= STABLE_READS_THRESHOLD) {  // Now 10 consecutive good reads (1 second)
            resetLock();
            stableReads = 0;
            log("Sensor recovered, safety lock released after %d stable reads", STABLE_READS_THRESHOLD);
        }
    }
}

/**
 * @brief Trigger safety lock on critical event
 */
void SafetyGuard::triggerLock(SafetyEvent event) {
    if (!locked) {
        locked = true;
        lastEvent = event;
        lockTime = millis();
        modeBeforeLock = ControlSystem::getMode();
        ControlSystem::setMode(MODE_LOCK);
        ControlSystem::enablePTC(false);  // RENAMED from enableHeater
        // Force PTC off via PWM driver
        PWMDriver::setPTCPWM(0);  // RENAMED from setHeaterPWM
    }
}

/**
 * @brief Get the last safety event
 */
SafetyEvent SafetyGuard::getLastEvent() {
    return lastEvent;
}

/**
 * @brief Check if system is locked
 */
bool SafetyGuard::isLocked() {
    return locked;
}

/**
 * @brief Reset the safety lock
 */
void SafetyGuard::resetLock() {
    locked = false;
    lastEvent = SAFETY_NONE;
    sensorFailureCount = 0;
    outOfRangeCount = 0;
    // Restore previous mode
    ControlSystem::setMode(modeBeforeLock);
}

/**
 * @brief Get the operating mode before lock
 */
OperatingMode SafetyGuard::getSafeMode() {
    return modeBeforeLock;
}

// REMOVED: notifyHeatingStart() and notifyHeatingStop() (v2.0 - now tracked internally)

/**
 * @brief Get the time when lock was triggered
 */
unsigned long SafetyGuard::getLockTime() {
    return lockTime;
}

/**
 * @brief Get human-readable name of safety event
 */
const char* SafetyGuard::getEventName(SafetyEvent event) {
    switch (event) {
        case SAFETY_NONE:
            return "None";
        case SAFETY_OVERTEMP:
            return "Over Temperature";
        case SAFETY_SENSOR_FAILURE:
            return "Sensor Failure";
        case SAFETY_TEMP_RISE_FAILURE:
            return "Temp Rise Failure";
        case SAFETY_OUT_OF_RANGE:
            return "Out of Range";
        default:
            return "Unknown";
    }
}
