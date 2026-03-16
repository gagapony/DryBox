#ifndef SAFETYGUARD_H
#define SAFETYGUARD_H

#include <Arduino.h>
#include "config.h"
#include "ControlSystem.h"

// REMOVED: Duplicate SafetyEvent enum definition - now using definition from config.h

class SafetyGuard {
public:
    /**
     * Initialize safety guard
     */
    static void init();

    /**
     * Check safety conditions (call periodically from control task) - v2.1
     * @param temp Current temperature reading
     * @param humidity Current humidity reading
     * @param sensorOK True if sensor read was successful
     */
    static void check(float temp, float humidity, bool sensorOK);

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

    // REMOVED: notifyHeatingStart/notifyHeatingStop (v2.0 - now tracked internally via state.ptcPWM)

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
    static bool overtempActive;  // FIX: Track overtemp state for hysteresis
    static bool wasHeating;  // FIX: Moved from local static for multi-task safety

    /**
     * Trigger safety lock
     * @param event SafetyEvent that triggered the lock
     */
    static void triggerLock(SafetyEvent event);
};

#endif // SAFETYGUARD_H
