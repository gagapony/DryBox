# Lock and State Simplification Plan

**Date:** 2026-03-16
**Author:** Architect
**Status:** Draft for Linus Reviewer

---

## Overview

Simplify lock mechanism, unify state access, and correct input event handling logic to reduce complexity and improve maintainability.

---

## Issue 1: Lock Scope

### Current Problem
Locks are scattered across individual get/update methods, increasing complexity:
- `getState()`, `getTargetHumidity()`, `getTargetTemp()`, `getPTCPWM()`, `getFanPWM()`, `getMode()`, `isPTCEnabled()` each have separate locks
- `updateSensorReadings()`, `updateNetworkState()`, `setTargetHumidity()`, `setTargetTemp()`, `enablePTC()`, `setMode()` each have separate locks
- **Impact:** Harder to reason about concurrency, increased risk of deadlocks, more code paths to validate

### Chosen Solution: **Option B**
**Unify lock mechanism in centralized getState/setState methods, eliminate fragmented locks.**

#### Rationale for Option B
1. **Simpler:** Reduces number of lock points from ~14 to 2 (getState, setState)
2. **Safer:** Reduces risk of deadlocks from multiple lock acquisitions
3. **Cleaner:** Eliminates repeated lock boilerplate code
4. **Easier to audit:** All state access goes through 2 well-defined gateways
5. **Performance:** Lock held briefly during copy operations (same as current)

#### Implementation Changes

**1. Remove locks from individual getter/setter methods:**

```cpp
// BEFORE (current - scattered locks)
float ControlSystem::getTargetTemp() {
    portENTER_CRITICAL(&stateMutex);
    float value = state.targetTemp;
    portEXIT_CRITICAL(&stateMutex);
    return value;
}

// AFTER (simplified - no lock)
float ControlSystem::getTargetTemp() {
    return state.targetTemp;
}
```

**2. Centralize lock in getState/setState methods:**

```cpp
// Unified state getter (already exists with lock - keep as is)
SystemState ControlSystem::getState() {
    portENTER_CRITICAL(&stateMutex);
    SystemState copy = state;
    portEXIT_CRITICAL(&stateMutex);
    return copy;
}

// Unified state setter (NEW)
void ControlSystem::setState(const SystemState& newState) {
    portENTER_CRITICAL(&stateMutex);
    state = newState;
    portEXIT_CRITICAL(&stateMutex);
}
```

**3. Update runControlCycle to use unified approach:**

```cpp
void ControlSystem::runControlCycle() {
    // Get state (with lock)
    SystemState localState = getState();

    // Compute control outputs (no lock needed)
    uint8_t desiredPTCPWM = computePTCPWM(localState);
    uint8_t desiredFanPWM = computeFanPWM(localState);

    // Update and set back (with lock)
    localState.ptcPWM = desiredPTCPWM;
    localState.fanPWM = desiredFanPWM;
    setState(localState);

    // Apply PWM outputs
    PWMDriver::setPTCPWM(desiredPTCPWM);
    PWMDriver::setFanPWM(desiredFanPWM);
}
```

**4. Update task tasks to use unified approach:**

```cpp
// taskControl
float temp, humidity;
SHT30Driver::readTemperatureHumidity(temp, humidity);

SystemState state = ControlSystem::getState();
state.currentTemp = temp;
state.currentHumidity = humidity;
ControlSystem::setState(state);

// taskNetwork
SystemState state = ControlSystem::getState();
state.wifiConnected = wifiConnected;
state.mqttConnected = mqttConnected;
ControlSystem::setState(state);
```

---

## Issue 2: temp/humidity Variables

### Current Problem
Already using correct approach in current code:
- `SystemState state = ControlSystem::getState()` is used in tasks
- No separate temp/humidity local variables causing duplication

### Action: No Changes Needed
Current implementation already follows best practices. The main tasks (taskControl, taskDisplay, taskNetwork) correctly use:
1. `SystemState state = getState()` - get copy
2. Modify local copy
3. `setState(state)` - write back atomically

**Validation:** Verify all code paths follow this pattern (no new changes required).

---

## Issue 3: processInputEvent Logic

### Current Problem
Two bugs in main.cpp::processInputEvent():

**Bug 1: Wrong Mode Check**
```cpp
// CURRENT (wrong)
if (currentMode != MODE_READONLY) {
    // Allows adjustment in AUTO and MANUAL
}
```

**Bug 2: Wrong Parameter**
```cpp
// CURRENT (wrong)
float currentTarget = ControlSystem::getTargetHumidity();
float newTarget = ...;
ControlSystem::setTargetHumidity(newTarget);  // Setting humidity, not temperature!
```

### User-Defined Behavior
**UP/DOWN Button Behavior by Mode:**

| Mode | UP/DOWN Action | Rationale |
|------|----------------|-----------|
| **MANUAL** | Adjust target temperature (30-50°C, step: TEMP_STEP_C) | User controls PTC ON/OFF, temperature setting is relevant |
| **AUTO** | **Disabled (no action)** | Automatic PID regulation, no user parameter adjustment needed |
| **READONLY** | **Disabled (no action)** | Read-only mode, all control inputs disabled |

**PTC ON/OFF Logic:**
- **AUTO/MANUAL mode:** PTC can be ON (AUTO=PID-controlled, MANUAL=user-controlled via ptcEnabled)
- **READONLY mode:** PTC forced OFF (safety/read-only)

### Implementation Changes

```cpp
void processInputEvent(InputEvent event) {
    OperatingMode currentMode = ControlSystem::getMode();

    switch (event) {
        case INPUT_UP_PRESS:
        case INPUT_DOWN_PRESS:
            // USER DECISION: Only MANUAL mode can adjust target temperature
            if (currentMode == MODE_MANUAL) {
                float currentTarget = ControlSystem::getTargetTemp();
                float newTarget = (event == INPUT_UP_PRESS) ?
                    currentTarget + TEMP_STEP_C :
                    currentTarget - TEMP_STEP_C;
                ControlSystem::setTargetTemp(newTarget);
                log("Target temp %s to %.0f°C",
                    event == INPUT_UP_PRESS ? "increased" : "decreased",
                    newTarget);
            }
            // AUTO and READONLY modes: UP/DOWN disabled (no action)
            break;

        case INPUT_MODE_PRESS:
            // Short press: cycle modes (AUTO → MANUAL → READONLY → AUTO)
            {
                OperatingMode newMode = (OperatingMode)((currentMode + 1) % NUM_MODES);
                ControlSystem::setMode(newMode);
            }
            break;

        case INPUT_UP_LONG_PRESS:
        case INPUT_DOWN_LONG_PRESS:
        case INPUT_MODE_LONG_PRESS:
            // Reserved for future features
            log("Long press detected (reserved for future features)");
            break;

        case INPUT_NONE:
        default:
            break;
    }
}
```

**Configuration Constants Required:**
```cpp
// Added to config.h (TEMP_STEP_C)
#define TEMP_STEP_C 1.0f  // Temperature adjustment step in manual mode
```

---

## Summary of Changes

| File | Changes |
|------|---------|
| `ControlSystem.h` | Add `void setState(const SystemState& newState);` |
| `ControlSystem.cpp` | Remove locks from individual getters/setters (~14 methods)<br>Implement `setState()` with lock<br>Update `runControlCycle()` to use unified getState/setState |
| `main.cpp` | Fix `processInputEvent()`:<br>- Change mode check to `currentMode == MODE_MANUAL`<br>- Change humidity adjustment to temperature adjustment<br>- Add `TEMP_STEP_C` to config.h |
| `config.h` | Add `#define TEMP_STEP_C 1.0f` if not present |

---

## Benefits

1. **Reduced Complexity:** Locks centralized from ~14 points to 2 points
2. **Safer Concurrency:** Lower deadlock risk, easier to reason about
3. **Cleaner Code:** Eliminates repetitive lock boilerplate
4. **Correct Behavior:** Manual mode adjusts temperature (not humidity), only in manual mode
5. **Better Maintainability:** Fewer lock sites to audit and maintain

---

## Dependencies

- Requires Linus Reviewer approval before Developer implementation
- After approval, Developer implements changes per this plan
- Auditor validates changes with static_check and logic_verify
