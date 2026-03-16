# Feature Switch Implementation - Change Summary

**Document Version:** 1.2
**Date:** 2026-03-12
**Author:** Architect
**Purpose:** Document the addition of Feature Switch (READONLY Mode) functionality

---

## Overview

A new "Feature Switch" has been added to the Smart Drying Module that allows users to toggle between normal heating operation (AUTO/MANUAL modes) and read-only monitoring mode (READONLY). This feature is activated via a long press on the MODE button.

---

## Requirement Changes (REQUIREMENTS.md)

### 1. Operating Modes (FR-3.3.3)
**Added:**
- **Mode 4: READONLY Mode** - Read-only monitoring mode
  - Temperature and humidity display only
  - Cannot adjust target temperature (UP/DOWN buttons ignored)
  - Heater forced off
  - Fan operation disabled
  - Can still view all sensor readings and system status

**Updated:**
- Mode cycling: AUTO → MANUAL → READONLY → LOCK → AUTO
- MODE button long press: Toggles feature enable/disable

### 2. Button Functions (FR-3.3.2)
**Updated table:**
| Button | Short Press (<1s) | Long Press (>1s) |
|--------|-------------------|------------------|
| UP (GPIO3) | Increase target temp (+1°C) - disabled in LOCK/READONLY modes | Reserved |
| DOWN (GPIO4) | Decrease target temp (-1°C) - disabled in LOCK/READONLY modes | Reserved |
| MODE (GPIO5) | Cycle modes (AUTO → MANUAL → READONLY → LOCK) | Toggle feature switch (ON/OFF) |

### 3. Feature Switch Documentation (FR-3.3.4 - NEW)
**Added new section:**
- Feature Switch behavior when ON/OFF
- Activation method (long press MODE button)
- READONLY mode detailed behavior
- Switch state preservation

### 4. Display System (FR-3.5)
**Updated display layouts:**
- Added READONLY mode layout:
  ```
  L1: Temp: 45.5°C  Hum: 65.2%
  L2: --- READ ONLY MODE ---
  L3: Feature: OFF
  L4: WiFi: OK MQTT: OK [READ]
  ```
- Added READONLY mode column to display content table

### 5. Acceptance Criteria (9.1)
**Added tests:**
- MODE button short press cycles: AUTO → MANUAL → READONLY → LOCK → AUTO
- MODE button long press toggles feature switch (ON ↔ OFF)
- Feature switch OFF forces READONLY mode
- READONLY mode disables UP/DOWN buttons
- READONLY mode forces heater off
- READONLY mode disables fan
- READONLY mode shows "READ ONLY MODE" on display
- READONLY mode shows feature switch state (ON/OFF)
- Feature switch ON allows normal AUTO/MANUAL operation

### 6. State Machine (Section 6.4)
**Updated:**
- Added MODE_READONLY = 3 to OperatingMode enum
- Updated mode transitions to include READONLY
- Added Feature Switch states (ON/OFF)

---

## Implementation Plan Changes (PLAN.md)

### 1. Configuration (config.h)
**Updated constants:**
```cpp
enum OperatingMode {
    MODE_AUTO = 0,
    MODE_MANUAL = 1,
    MODE_LOCK = 2,
    MODE_READONLY = 3  // NEW
};

#define MODE_NAME_READONLY          "READ"
#define NUM_MODES                   4
#define FEATURE_ENABLED             true
#define FEATURE_DISABLED            false
```

### 2. ControlSystem Module
**Added methods:**
- `static bool isFeatureEnabled()`
- `static void setFeatureEnabled(bool enabled)`

**Added state variable:**
- `static bool featureEnabled`

**Updated logic:**
- `update()` now checks `featureEnabled` and `mode != MODE_READONLY` before heating
- READONLY mode forces heater and fan off
- `setFeatureEnabled(false)` forces READONLY mode (unless in LOCK)

### 3. DisplayManager Module
**Updated method signature:**
```cpp
static void update(float tempC, float humidity, float targetTemp,
                  uint8_t heatPWM, uint8_t fanPWM, uint16_t fanRPM,
                  bool wifiOK, bool mqttOK, const char* mode,
                  bool featureEnabled, bool isReadonlyMode);  // NEW params
```

**Updated display logic:**
- Two display layouts based on `isReadonlyMode`
- READONLY: line 2 shows "--- READ ONLY MODE ---", line 3 shows "Feature: ON/OFF"
- Normal: unchanged layout

### 4. InputHandler Module
**Updated processInputEvent() logic:**
```cpp
case INPUT_MODE_LONG_PRESS:
    if (currentMode != MODE_LOCK) {
        bool newState = !ControlSystem::isFeatureEnabled();
        ControlSystem::setFeatureEnabled(newState);
    }
    break;
```

### 5. Main Integration (main.cpp)
**Updated taskDisplay():**
- Extract `isReadonlyMode` from ControlSystem::getMode()
- Get `featureEnabled` from ControlSystem::isFeatureEnabled()
- Pass both to DisplayManager::update()

**Updated processInputEvent():**
- Handle INPUT_MODE_LONG_PRESS
- Ignore UP/DOWN in READONLY mode
- Cycle through 4 modes (includes READONLY)

### 6. Testing Plan (Phase 7)
**Added test cases:**
- TC-004: Mode Switch Short Press (4 modes)
- TC-005: Feature Switch Toggle
- TC-006: Feature Switch OFF
- TC-007: READONLY Mode (buttons ignored)
- TC-008: READONLY Heater (forced off)
- TC-009: READONLY Display
- TC-010: Feature Switch ON
- Renumbered existing tests TC-011 to TC-017

---

## Code Impact Summary

### Files Modified
1. **REQUIREMENTS.md** - Updated with feature switch requirements
2. **PLAN.md** - Updated implementation plan

### Files to be Modified (by Developer)
1. **src/config.h** - Add MODE_READONLY, NUM_MODES=4, feature switch constants
2. **src/ControlSystem.h** - Add isFeatureEnabled(), setFeatureEnabled()
3. **src/ControlSystem.cpp** - Implement feature switch logic, handle READONLY mode
4. **src/DisplayManager.h** - Update update() signature
5. **src/DisplayManager.cpp** - Implement READONLY display layout
6. **src/main.cpp** - Update processInputEvent() and taskDisplay()

### Files Not Modified
- src/InputHandler.h/.cpp (already supports INPUT_MODE_LONG_PRESS)
- src/ButtonDriver.h/.cpp (no changes needed)
- src/PWMDriver.h/.cpp (no changes needed)
- src/PIDController.h/.cpp (no changes needed)
- src/SafetyGuard.h/.cpp (no changes needed)
- src/NetworkManager.h/.cpp (no changes needed)
- src/I2CDriver.h/.cpp (no changes needed)
- src/SHT30Driver.h/.cpp (no changes needed)

---

## Behavior Changes

### Before (v1.1)
- MODE button: AUTO → MANUAL → LOCK → AUTO
- Long press MODE button: Reserved (no action)
- Always can adjust temperature unless in LOCK mode

### After (v1.2)
- MODE button short press: AUTO → MANUAL → READONLY → LOCK → AUTO
- MODE button long press: Toggles feature switch (ON/OFF)
- When feature OFF: READONLY mode, cannot adjust temperature, heater/fan off
- When feature ON: Normal AUTO/MANUAL operation

---

## Backward Compatibility

**Breaking Changes:** None

**User Impact:**
- Users now have an additional mode (READONLY) for monitoring-only use
- Long press MODE button has new function (toggle feature)
- Default behavior at boot: Feature ON (heating enabled), same as before

---

## Acceptance Criteria Summary

All new functionality must pass these tests:
- [ ] MODE_LONG_PRESS toggles feature switch
- [ ] Feature OFF forces READONLY mode
- [ ] READONLY disables UP/DOWN buttons
- [ ] READONLY forces heater/fan off
- [ ] READONLY display shows correct layout
- [ ] Feature ON allows normal operation

---

## Ready for Development

**Status:** ✅ Documentation complete
**Next Phase:** Developer
**Estimated Effort:** 2-3 hours
**Risk Level:** Low (well-contained feature, no breaking changes)

---

## Sign-off

**Architect:** Complete
**Linus Reviewer:** Pending
**Main Agent:** Ready to spawn Developer subagent
