#ifndef SAFETYGUARD_H
#define SAFETYGUARD_H

#include <Arduino.h>
#include "config.h"

enum SafetyEvent {
    SAFETY_NONE = 0,
    SAFETY_OVERTEMP,
    SAFETY_SENSOR_FAILURE,
    SAFETY_TEMP_RISE_FAILURE,
    SAFETY_OUT_OF_RANGE
};

class SafetyGuard {
public:
    /**
     * Initialize safety guard
     */
    static void init();

    /**
     * Check safety conditions (call periodically from control task)
     * @param currentTemp Current temperature reading
     * @param humidity Current humidity reading
     * @param sensorOK True if sensor read was successful
     */
    static void check(float currentTemp, float humidity, bool sensorOK);

    /**
     * Get last safety event
     * @return Last SafetyEvent that occurred
     */
    static SafetyEvent getLastEvent();

    /**
     * Check if system is locked due to safety event
     * @return true if locked, false otherwise
     */
    static bool isLocked();

    /**
     * Reset safety lock (manual reset)
     */
    static void resetLock();

    /**
     * Get operating mode before lock (for restore)
     * @return OperatingMode that was active before lock
     */
    static OperatingMode getSafeMode();

    /**
     * Notify that heating has started (for temp rise test)
     * @param currentTemp Current temperature when heating starts
     */
    static void notifyHeatingStart(float currentTemp);

    /**
     * Notify that heating has stopped (reset temp rise test)
     * CRITICAL: Must be called when heater stops to avoid false lock during cooling
     */
    static void notifyHeatingStop();

    /**
     * Get safety lock time
     * @return Time when lock was triggered (millis)
     */
    static unsigned long getLockTime();

    /**
     * Get safety event name as string
     * @param event SafetyEvent
     * @return String representation
     */
    static const char* getEventName(SafetyEvent event);

private:
    static bool locked;
    static SafetyEvent lastEvent;
    static unsigned long lockTime;
    static int sensorFailureCount;
    static int outOfRangeCount;
    static unsigned long lastRecoveryAttempt;
    static unsigned long heatingStartTime;
    static float tempAtHeatingStart;
    static OperatingMode modeBeforeLock;
    static int stableReads;  // Counter for consecutive stable reads for auto-unlock

    /**
     * Trigger safety lock
     * @param event SafetyEvent that triggered the lock
     */
    static void triggerLock(SafetyEvent event);
};

#endif // SAFETYGUARD_H
