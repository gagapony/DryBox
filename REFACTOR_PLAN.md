# REFACTOR_PLAN.md - Smart Drying Module Refactoring Plan

**Project:** Smart Drying Module (智能烘干模组)
**MCU:** ESP32-C3
**Date:** 2026-03-16
**Version:** 2.0

---

## 1. Overview

### 1.1 Refactoring Objectives
This refactoring plan implements the major redesign from temperature-based control to humidity-based control, with the following goals:

1. **Switch to Humidity-Based PTC Control**: Replace temperature-based PID with humidity-based PID for PTC heater control
2. **Simplify Fan Control**: Remove cooldown timer, replace with temperature threshold-based fan control
3. **Unify State Management**: Consolidate all system state into a single SystemState structure
4. **Eliminate Redundant Logic**: Remove duplicate state tracking, temporary variables, and unused code
5. **Clean Up Files**: Delete redundant files, consolidate documentation

### 1.2 Refactoring Principles
- **Single Source of Truth**: All state stored in SystemState structure
- **No Temporary Variables**: All calculations use state structure directly
- **Execution-Time Decisions**: All checks happen at execution time, not pre-calculated
- **Safety First**: Maintain all safety interlocks and constraints
- **Minimal Breaking Changes**: Keep external interfaces (MQTT, buttons) consistent where possible

---

## 2. Current Code Analysis (v1.6)

### 2.1 Current State Management Issues

#### Problem 1: Scattered State Variables
**Current State:**
```cpp
// ControlSystem.cpp - Scattered state variables
static float targetTemp;
static uint8_t heaterPWM;
static uint8_t fanPWM;
static bool heaterEnabled;
static OperatingMode mode;
static bool featureEnabled;
static OperatingMode modeBeforeReadOnly;
static unsigned long softStartTime;
static bool softStartActive;
static unsigned long coolDownStartTime;
static bool coolDownActive;
static bool wasHeating;
```

**Issues:**
- State scattered across multiple static variables
- No unified structure for easy access
- Duplicate state tracking (wasHeating, coolDownActive)
- Main.cpp also maintains its own SystemState struct

**Impact:**
- Difficult to track state changes
- Potential for state inconsistency
- Redundant state management code

#### Problem 2: Temporary Variables in Control Logic
**Current Code:**
```cpp
// ControlSystem.cpp - update() method
void ControlSystem::update(float currentTemp, float targetTemp) {
    uint8_t desiredFanPWM = 0;
    uint8_t desiredHeaterPWM = 0;

    // Calculate desiredHeaterPWM based on mode
    switch (mode) {
        case MODE_AUTO:
            // ...
            desiredHeaterPWM = (uint8_t)pid.compute(targetTemp, currentTemp);
            break;
        // ...
    }

    // Calculate desiredFanPWM based on mode
    switch (mode) {
        case MODE_AUTO:
            // ...
            desiredFanPWM = (uint8_t)fanPID.compute(0, currentTemp);
            break;
        // ...
    }

    // Apply PWM
    PWMDriver::setHeaterPWM(desiredHeaterPWM);
    PWMDriver::setFanPWM(desiredFanPWM);

    // Store state
    heaterPWM = desiredHeaterPWM;
    fanPWM = desiredFanPWM;
}
```

**Issues:**
- Temporary variables (desiredHeaterPWM, desiredFanPWM) used for calculation
- State stored in multiple places (local variables + static variables)
- Redundant state updates

**Impact:**
- Confusing state flow
- Potential for stale state
- More code than necessary

#### Problem 3: Cooldown State Machine Complexity
**Current Code:**
```cpp
// ControlSystem.cpp - Cooldown state machine
bool isHeating = (desiredHeaterPWM > 0);

// Detect transition from heating to not heating
if (wasHeating && !isHeating) {
    coolDownStartTime = millis();
    coolDownActive = true;
}

// Check if cooldown period is over
if (coolDownActive && (millis() - coolDownStartTime >= FAN_COOLDOWN_DURATION_MS)) {
    coolDownActive = false;
}

// Update wasHeating for next cycle
wasHeating = isHeating;
```

**Issues:**
- Three state variables: coolDownStartTime, coolDownActive, wasHeating
- Time-based logic (60-second fixed timer)
- Complex state transitions
- Not responsive to actual temperature

**Impact:**
- Fan may run too long or not long enough
- Complex code
- Not adaptive to actual cooling needs

### 2.2 Current PTC Control Issues

#### Problem 4: Temperature-Based PTC Control
**Current Logic:**
```cpp
// ControlSystem.cpp - Temperature-based PID
if (mode == MODE_AUTO) {
    desiredHeaterPWM = (uint8_t)pid.compute(targetTemp, currentTemp);
}
```

**Issues:**
- Controls temperature, not humidity (user requirement: humidity control)
- targetTemp, TEMP_MIN_C, TEMP_MAX_C, TEMP_DEFAULT_C constants
- Not aligned with drying process (humidity is the key metric)

**Impact:**
- Not meeting user requirements
- Wrong control variable for drying process

### 2.3 Current Fan Control Issues

#### Problem 5: Fan Control with Cooldown Timer
**Current Logic:**
```cpp
// ControlSystem.cpp - Fan control with cooldown
if (isHeating) {
    uint8_t pidFanPWM = (uint8_t)fanPID.compute(0, currentTemp);
    desiredFanPWM = max(pidFanPWM, FAN_MIN_PERCENT_WHILE_HEATING);
} else if (coolDownActive) {
    desiredFanPWM = (uint8_t)fanPID.compute(0, currentTemp);
}
```

**Issues:**
- Cooldown timer fixed at 60 seconds (FAN_COOLDOWN_DURATION_MS)
- Not adaptive to actual temperature
- Complex state machine (coolDownActive, wasHeating)
- Fan may stop before box is cool enough, or run too long

**Impact:**
- Safety risk (fan stops too early)
- Energy waste (fan runs too long)
- Complex code

---

## 3. Refactoring Plan (v2.0)

### 3.1 Unified State Structure

#### Objective
Consolidate all system state into a single SystemState structure to eliminate redundancy and provide single source of truth.

#### Implementation
**File:** `src/ControlSystem.h`

```cpp
struct SystemState {
    // Sensor readings (from SHT30)
    float currentTemp;        // Current temperature (°C)
    float currentHumidity;    // Current humidity (%RH)

    // Control targets (user-adjustable)
    float targetHumidity;     // Target humidity threshold (%RH) - NEW
    float tempThreshold;      // Fan temperature threshold (°C) - NEW

    // PTC heater state
    OperatingMode mode;       // Operating mode (AUTO/MANUAL/LOCK/READONLY)
    uint8_t ptcPWM;          // PTC heater PWM (0-100)
    bool ptcEnabled;         // PTC heater enabled flag

    // Fan state
    uint8_t fanPWM;          // Fan PWM (0-100)

    // Feature switch
    bool featureEnabled;     // Feature switch state

    // Safety state
    SafetyEvent lastSafetyEvent;  // Last safety event
    bool safetyLocked;       // Safety lock active flag

    // Network state
    bool wifiConnected;      // WiFi connection status
    bool mqttConnected;     // MQTT connection status
};
```

#### Benefits
- Single source of truth for all state
- No duplicate state tracking
- Easy to pass state between modules
- Simplified state management
- Eliminates temporary variables

#### Files to Update
- `src/ControlSystem.h` - Add SystemState struct
- `src/ControlSystem.cpp` - Use SystemState instead of static variables
- `src/main.cpp` - Use SystemState instead of local struct
- `src/NetworkManager.h/.cpp` - Read from SystemState
- `src/DisplayManager.h/.cpp` - Read from SystemState

---

### 3.2 Humidity-Based PTC Control

#### Objective
Replace temperature-based PTC control with humidity-based control to meet user requirements for drying process.

#### Implementation
**File:** `src/ControlSystem.cpp`

**Before (Temperature-Based):**
```cpp
void ControlSystem::update(float currentTemp, float targetTemp) {
    // ...
    if (mode == MODE_AUTO) {
        desiredHeaterPWM = (uint8_t)pid.compute(targetTemp, currentTemp);
    }
}
```

**After (Humidity-Based):**
```cpp
void ControlSystem::updatePTCControl(SystemState& state) {
    uint8_t desiredPTCPWM = 0;

    switch (state.mode) {
        case MODE_AUTO:
            // Humidity-based PID control
            if (state.featureEnabled && state.ptcEnabled) {
                if (softStartActive) {
                    unsigned long elapsed = millis() - softStartTime;
                    if (elapsed >= SOFT_START_DURATION_MS) {
                        softStartActive = false;
                        float humidityError = state.targetHumidity - state.currentHumidity;
                        desiredPTCPWM = (uint8_t)ptcPID.compute(humidityError, 0);
                    } else {
                        desiredPTCPWM = (uint8_t)((elapsed * PERCENT_MAX) / SOFT_START_DURATION_MS);
                    }
                } else {
                    // Normal PID control based on humidity
                    float humidityError = state.targetHumidity - state.currentHumidity;
                    desiredPTCPWM = (uint8_t)ptcPID.compute(humidityError, 0);
                }
            }
            break;

        case MODE_MANUAL:
            // ON/OFF control
            if (state.featureEnabled && state.ptcEnabled) {
                desiredPTCPWM = PERCENT_MAX;  // 100% when ON
            }
            break;

        case MODE_LOCK:
            // Always ON (controlled by PID)
            float humidityError = state.targetHumidity - state.currentHumidity;
            desiredPTCPWM = (uint8_t)ptcPID.compute(humidityError, 0);
            break;

        case MODE_READONLY:
            // Always OFF
            desiredPTCPWM = 0;
            break;

        default:
            desiredPTCPWM = 0;
            break;
    }

    state.ptcPWM = desiredPTCPWM;
}
```

#### Benefits
- Meets user requirement (humidity-based control)
- Better suited for drying process
- Simplified mode logic
- Uses SystemState directly

#### Files to Update
- `src/ControlSystem.h` - Add ptcPID controller, updatePTCControl() method
- `src/ControlSystem.cpp` - Implement humidity-based control
- `src/config.h` - Add humidity constants, remove temperature control constants

---

### 3.3 Temperature Threshold-Based Fan Control

#### Objective
Remove cooldown timer logic, replace with temperature threshold-based fan control for better safety and responsiveness.

#### Implementation
**File:** `src/ControlSystem.cpp`

**Before (Cooldown Timer):**
```cpp
// Cooldown state machine
bool isHeating = (desiredHeaterPWM > 0);

if (wasHeating && !isHeating) {
    coolDownStartTime = millis();
    coolDownActive = true;
}

if (coolDownActive && (millis() - coolDownStartTime >= FAN_COOLDOWN_DURATION_MS)) {
    coolDownActive = false;
}

// Fan control with cooldown
if (isHeating) {
    uint8_t pidFanPWM = (uint8_t)fanPID.compute(0, currentTemp);
    desiredFanPWM = max(pidFanPWM, FAN_MIN_PERCENT_WHILE_HEATING);
} else if (coolDownActive) {
    desiredFanPWM = (uint8_t)fanPID.compute(0, currentTemp);
}
```

**After (Temperature Threshold):**
```cpp
void ControlSystem::updateFanControl(SystemState& state) {
    uint8_t desiredFanPWM = 0;

    // Safety Check 1: Temperature threshold interlock
    if (state.currentTemp > state.tempThreshold) {
        // Fan must run when temperature > threshold
        float tempError = state.currentTemp - state.tempThreshold;
        desiredFanPWM = (uint8_t)fanPID.compute(tempError, 0);
        // Apply minimum for threshold interlock
        if (desiredFanPWM < FAN_MIN_PERCENT_TEMP_THRESHOLD) {
            desiredFanPWM = FAN_MIN_PERCENT_TEMP_THRESHOLD;
        }
    }
    // Safety Check 2: PTC-Fan interlock
    else if (state.ptcPWM > 0) {
        // Fan must run when PTC is heating
        float tempError = state.currentTemp;  // Higher temp = higher fan
        desiredFanPWM = (uint8_t)fanPID.compute(tempError, 0);
        // Apply minimum for PTC interlock
        if (desiredFanPWM < FAN_MIN_PERCENT_PTC_ACTIVE) {
            desiredFanPWM = FAN_MIN_PERCENT_PTC_ACTIVE;
        }
    }
    // Normal operation: Fan off
    else {
        desiredFanPWM = 0;
    }

    state.fanPWM = desiredFanPWM;
}
```

#### Benefits
- Eliminates complex cooldown state machine
- More responsive (adapts to actual temperature)
- Safer (fan runs as long as needed)
- Simpler code
- Uses SystemState directly

#### Files to Update
- `src/ControlSystem.h` - Remove cooldown state variables, add updateFanControl() method
- `src/ControlSystem.cpp` - Implement temperature threshold control
- `src/config.h` - Add FAN_MIN_PERCENT_TEMP_THRESHOLD, remove FAN_COOLDOWN_DURATION_MS

---

### 3.4 Elimination of Temporary Variables

#### Objective
Remove temporary variables from control logic, use SystemState directly.

#### Implementation
**Before (Temporary Variables):**
```cpp
void ControlSystem::update(float currentTemp, float targetTemp) {
    uint8_t desiredFanPWM = 0;
    uint8_t desiredHeaterPWM = 0;

    // Calculate desiredHeaterPWM
    switch (mode) {
        case MODE_AUTO:
            desiredHeaterPWM = (uint8_t)pid.compute(targetTemp, currentTemp);
            break;
    }

    // Calculate desiredFanPWM
    switch (mode) {
        case MODE_AUTO:
            desiredFanPWM = (uint8_t)fanPID.compute(0, currentTemp);
            break;
    }

    // Apply PWM
    PWMDriver::setHeaterPWM(desiredHeaterPWM);
    PWMDriver::setFanPWM(desiredFanPWM);

    // Store state
    heaterPWM = desiredHeaterPWM;
    fanPWM = desiredFanPWM;
}
```

**After (Direct State Update):**
```cpp
void ControlSystem::update(SystemState& state) {
    // PTC control (direct state update)
    updatePTCControl(state);

    // Fan control (direct state update)
    updateFanControl(state);

    // Apply PWM (from state)
    PWMDriver::setPTCPWM(state.ptcPWM);
    PWMDriver::setFanPWM(state.fanPWM);
}

void ControlSystem::updatePTCControl(SystemState& state) {
    switch (state.mode) {
        case MODE_AUTO:
            if (state.featureEnabled && state.ptcEnabled) {
                float humidityError = state.targetHumidity - state.currentHumidity;
                state.ptcPWM = (uint8_t)ptcPID.compute(humidityError, 0);
            } else {
                state.ptcPWM = 0;
            }
            break;
        // ... other modes
    }
}

void ControlSystem::updateFanControl(SystemState& state) {
    if (state.currentTemp > state.tempThreshold) {
        float tempError = state.currentTemp - state.tempThreshold;
        state.fanPWM = (uint8_t)fanPID.compute(tempError, 0);
        if (state.fanPWM < FAN_MIN_PERCENT_TEMP_THRESHOLD) {
            state.fanPWM = FAN_MIN_PERCENT_TEMP_THRESHOLD;
        }
    } else if (state.ptcPWM > 0) {
        float tempError = state.currentTemp;
        state.fanPWM = (uint8_t)fanPID.compute(tempError, 0);
        if (state.fanPWM < FAN_MIN_PERCENT_PTC_ACTIVE) {
            state.fanPWM = FAN_MIN_PERCENT_PTC_ACTIVE;
        }
    } else {
        state.fanPWM = 0;
    }
}
```

#### Benefits
- No temporary variables
- Direct state updates
- Clearer code flow
- No redundant state storage

#### Files to Update
- `src/ControlSystem.h` - Update update() signature, add helper methods
- `src/ControlSystem.cpp` - Remove temporary variables, update directly

---

## 4. File Cleanup Plan

### 4.1 Files to Delete (Redundant Files)

#### Analysis Documents (Keep for Reference)
These files should be kept as historical documentation:
- ✅ `ARCHITECT_ANALYSIS_SUMMARY.md` - Keep for reference
- ✅ `ARCHITECT_FAN_PID_REPORT.md` - Keep for reference
- ✅ `ARCHITECT_OPTIMIZATION_SUMMARY.md` - Keep for reference
- ✅ `AUDIT_REPORT.md` - Keep for reference
- ✅ `CHANGES_v1.2.md` - Keep for reference
- ✅ `DEEP_OPTIMIZATION_ANALYSIS.md` - Keep for reference
- ✅ `DEVELOPMENT_GUIDE.md` - Keep for reference
- ✅ `FAN_PID_ANALYSIS.md` - Keep for reference
- ✅ `FAN_PID_IMPLEMENTATION_SUMMARY.md` - Keep for reference
- ✅ `FIX_PLAN.md` - Keep for reference
- ✅ `IMPROVEMENT_ANALYSIS.md` - Keep for reference
- ✅ `IMPLEMENTATION_SUMMARY_v1.4.md` - Keep for reference
- ✅ `OPTIMIZATION_ANALYSIS.md` - Keep for reference
- ✅ `OPTIMIZATION_CHANGES.md` - Keep for reference
- ✅ `OPTIMIZATION_PLAN.md` - Keep for reference
- ✅ `OPTIMIZATION_README.md` - Keep for reference
- ✅ `CRITICAL_FIXES.md` - Keep for reference
- ✅ `PIOENV_USAGE.md` - Keep for reference

**Reason**: These files document the evolution of the project and provide historical context. They are not redundant code, but historical documentation.

#### Backup Files (Delete if Found)
- ❌ `*.bak` - Delete all backup files
- ❌ `*~` - Delete all temporary files
- ❌ `.DS_Store` - Delete macOS metadata files
- ❌ `Thumbs.db` - Delete Windows thumbnail cache

**Files to Check:**
```bash
find . -name "*.bak" -type f
find . -name "*~" -type f
find . -name ".DS_Store" -type f
find . -name "Thumbs.db" -type f
```

#### Unused Code Files (Review and Delete)
None currently found. All source files are necessary for core functionality.

### 4.2 Constants to Remove from config.h

#### Temperature Control Constants (Remove)
```cpp
// DELETE - Replaced by humidity-based control
#define TEMP_MIN_C             30.0f
#define TEMP_MAX_C             75.0f
#define TEMP_DEFAULT_C         55.0f
#define TEMP_STEP_C            1.0f
```

**Replacement:**
```cpp
// ADD - Humidity control constants
#define HUMIDITY_MIN_PCT       30.0f
#define HUMIDITY_MAX_PCT       70.0f
#define HUMIDITY_DEFAULT_PCT   50.0f
#define HUMIDITY_STEP_PCT      5.0f
```

#### Fan Cooldown Constants (Remove)
```cpp
// DELETE - Cooldown logic removed
#define FAN_COOLDOWN_DURATION_MS       60000
#define FAN_COOLDOWN_PWM_PERCENT       70
```

**Replacement:**
```cpp
// ADD - Temperature threshold constant
#define TEMP_THRESHOLD_C       60.0f
#define FAN_MIN_PERCENT_TEMP_THRESHOLD  50
```

#### Updated Pin Names
```cpp
// RENAME - Heater → PTC (consistent with naming)
#define PIN_HEATER_PWM         1   // OLD
#define PIN_PTC_PWM            1   // NEW

#define PWM_FREQ_HEATER_HZ     200  // OLD
#define PWM_FREQ_PTC_HZ        200  // NEW
```

---

## 5. Code Changes Summary

### 5.1 ControlSystem.h Changes

#### Additions
- `struct SystemState` - Unified state structure
- `static SystemState state` - Single state instance
- `static PIDController ptcPID` - Humidity-based PTC PID controller
- `static void updatePTCControl(SystemState& state)` - PTC control helper
- `static void updateFanControl(SystemState& state)` - Fan control helper

#### Removals
- `static float targetTemp` - Replaced by state.targetHumidity
- `static bool heaterEnabled` - Replaced by state.ptcEnabled
- `static bool wasHeating` - Cooldown logic removed
- `static unsigned long coolDownStartTime` - Cooldown logic removed
- `static bool coolDownActive` - Cooldown logic removed
- `static uint8_t manualHeaterPWM` - Replaced by mode-based logic

#### Updates
- `static void update(float currentTemp, float targetTemp)` → `static void update(SystemState& state)`
- `static void setTargetTemp(float tempC)` → `static void setTargetHumidity(float humidityPct)`
- `static void enableHeater(bool enable)` → `static void enablePTC(bool enable)`

### 5.2 ControlSystem.cpp Changes

#### Major Refactoring
1. Replace all static variables with SystemState access
2. Remove cooldown state machine (wasHeating, coolDownActive, coolDownStartTime)
3. Implement humidity-based PTC control in updatePTCControl()
4. Implement temperature threshold-based fan control in updateFanControl()
5. Remove temporary variables (desiredHeaterPWM, desiredFanPWM)
6. Update all method signatures to use SystemState

#### Code Reduction
- Expected reduction: ~150-200 lines of code
- Removed: Cooldown state machine (~30 lines)
- Removed: Temperature-based PTC logic (~20 lines)
- Removed: Temporary variable logic (~20 lines)
- Removed: Redundant state storage (~10 lines)
- Added: Humidity-based PTC logic (~40 lines)
- Added: Temperature threshold fan logic (~40 lines)
- Net change: -100 to -150 lines

### 5.3 main.cpp Changes

#### Updates
1. Replace local SystemState struct with ControlSystem::getState()
2. Update processInputEvent() to handle humidity adjustment
3. Remove cooldown-related logic (if any)
4. Update display parameters (targetHumidity instead of targetTemp)

#### Code Impact
- Minimal changes (main.cpp already uses SystemState struct)
- Update function calls to match new API
- Update display strings

### 5.4 NetworkManager.cpp Changes

#### Updates
1. Update buildStateJSON() to include targetHumidity
2. Update handleCommand() to process target_humidity commands
3. Update HA discovery payload (min_humidity, max_humidity, humidity_step)

#### JSON Payload Changes
```json
// OLD
{
  "target_temperature": 55.0,
  "heater_power": 75
}

// NEW
{
  "target_humidity": 50.0,
  "ptc_power": 75
}
```

### 5.5 DisplayManager.cpp Changes

#### Updates
1. Update display layout to show targetHumidity and tempThreshold
2. Update line strings to show humidity instead of temperature target

#### Display Layout Changes
```
// OLD
L2: Target: 55°C  Heat: 75%

// NEW
L2: Target: 50%RH PTC: 75%
L3: Fan: 80%  Thresh: 60°C
```

---

## 6. Refactoring Steps

### Step 1: Update config.h (1 hour)
- [ ] Add HUMIDITY_MIN_PCT, HUMIDITY_MAX_PCT, HUMIDITY_DEFAULT_PCT, HUMIDITY_STEP_PCT
- [ ] Add TEMP_THRESHOLD_C
- [ ] Add FAN_MIN_PERCENT_TEMP_THRESHOLD
- [ ] Remove TEMP_MIN_C, TEMP_MAX_C, TEMP_DEFAULT_C, TEMP_STEP_C
- [ ] Remove FAN_COOLDOWN_DURATION_MS, FAN_COOLDOWN_PWM_PERCENT
- [ ] Rename PIN_HEATER_PWM → PIN_PTC_PWM
- [ ] Rename PWM_FREQ_HEATER_HZ → PWM_FREQ_PTC_HZ

### Step 2: Update ControlSystem.h (2 hours)
- [ ] Add struct SystemState definition
- [ ] Add static SystemState state member
- [ ] Add static PIDController ptcPID member
- [ ] Add updatePTCControl() and updateFanControl() helper methods
- [ ] Remove cooldown state variables (wasHeating, coolDownActive, coolDownStartTime)
- [ ] Update method signatures (setTargetHumidity, enablePTC, etc.)

### Step 3: Update ControlSystem.cpp (4 hours)
- [ ] Implement updatePTCControl() with humidity-based logic
- [ ] Implement updateFanControl() with temperature threshold logic
- [ ] Remove cooldown state machine code
- [ ] Remove temporary variables from update()
- [ ] Update all methods to use SystemState
- [ ] Remove manualHeaterPWM (replaced by mode logic)
- [ ] Update main update() loop to call helper methods

### Step 4: Update main.cpp (2 hours)
- [ ] Use ControlSystem::getState() instead of local struct
- [ ] Update processInputEvent() for humidity adjustment
- [ ] Update taskControl() to pass SystemState to update()
- [ ] Update taskDisplay() to read from SystemState
- [ ] Update taskNetwork() to read from SystemState

### Step 5: Update NetworkManager.cpp (2 hours)
- [ ] Update buildStateJSON() to include targetHumidity
- [ ] Update HA discovery payload
- [ ] Update handleCommand() to process target_humidity
- [ ] Update MQTT command handling

### Step 6: Update DisplayManager.cpp (1 hour)
- [ ] Update display layout (targetHumidity, tempThreshold)
- [ ] Update line strings
- [ ] Update update() method signature

### Step 7: Update InputHandler.cpp (1 hour)
- [ ] Verify button logic still works
- [ ] No changes expected (mode logic unchanged)

### Step 8: Clean Up Files (0.5 hours)
- [ ] Delete backup files (*.bak, *~, .DS_Store, Thumbs.db)
- [ ] Review analysis documents (keep for reference)
- [ ] Verify no unused source files

### Step 9: Compile and Test (4 hours)
- [ ] Compile project (PlatformIO build)
- [ ] Fix compilation errors
- [ ] Run unit tests (if available)
- [ ] Manual testing with hardware

### Step 10: Documentation Updates (1 hour)
- [ ] Update this document with actual results
- [ ] Update REQUIREMENTS.md if needed
- [ ] Update PLAN.md if needed
- [ ] Add refactoring notes to CHANGELOG

**Total Estimated Time:** 18.5 hours

---

## 7. Testing Strategy

### 7.1 Unit Testing

#### PTC Control Tests
- [ ] AUTO mode: PTC turns on when humidity > target
- [ ] AUTO mode: PTC turns off when humidity ≤ target
- [ ] AUTO mode: PTC responds to humidity changes
- [ ] MANUAL mode: PTC ON = 100% PWM
- [ ] MANUAL mode: PTC OFF = 0% PWM
- [ ] LOCK mode: PTC stays ON
- [ ] READONLY mode: PTC stays OFF
- [ ] Soft-start completes in 3 seconds

#### Fan Control Tests
- [ ] Fan ON when PTC ON (safety interlock)
- [ ] Fan ≥70% when PTC ON (minimum)
- [ ] Fan ON when temperature > threshold
- [ ] Fan ≥50% when temperature > threshold (minimum)
- [ ] Fan OFF when PTC OFF AND temperature ≤ threshold
- [ ] Fan speed increases with temperature

#### State Management Tests
- [ ] SystemState is single source of truth
- [ ] No temporary variables in control logic
- [ ] State updates are atomic
- [ ] All modules read from SystemState

### 7.2 Integration Testing

#### System-Level Tests
- [ ] System boots successfully
- [ ] All tasks create and run
- [ ] Control loop runs at 100ms
- [ ] Display updates at 500ms
- [ ] WiFi connects and stays connected
- [ ] MQTT publishes and receives messages
- [ ] Buttons respond correctly

#### End-to-End Tests
- [ ] Set target humidity to 50%RH, humidity reaches 50%RH ±5%
- [ ] PTC ON/OFF works in MANUAL mode
- [ ] Mode switching works (AUTO → MANUAL → READONLY → LOCK)
- [ ] Fan runs when PTC ON
- [ ] Fan runs when temperature > threshold
- [ ] Safety lock activates at >75°C

### 7.3 Regression Testing

#### Ensure No Regressions
- [ ] All v1.6 functionality still works (except temperature control)
- [ ] No new bugs introduced
- [ ] Performance not degraded
- [ ] Memory usage not increased significantly
- [ ] CPU usage still <3%

---

## 8. Rollback Plan

### 8.1 Rollback Triggers
If any of the following occur, rollback to v1.6:
- System fails to boot or crashes
- Safety mechanisms fail (fan not running when PTC ON)
- Critical functionality broken (buttons, display, MQTT)
- Performance degradation (CPU >3%, memory leaks)
- Unsolvable compilation errors

### 8.2 Rollback Procedure
1. **Identify problematic change**
2. **Revert specific changes** (use git if available, or manual revert)
3. **Re-test to verify fix**
4. **Document rollback reason**
5. **Proceed with remaining changes**

### 8.3 Rollback Priority
1. **High Priority**: Safety issues (fan interlock, over-temperature)
2. **Medium Priority**: Functional issues (PTC not working, display not updating)
3. **Low Priority**: Performance issues (CPU usage, memory)

---

## 9. Success Criteria

### 9.1 Functional Success
- [ ] Humidity-based PTC control working
- [ ] Temperature threshold-based fan control working
- [ ] All safety interlocks working
- [ ] All modes working (AUTO/MANUAL/LOCK/READONLY)
- [ ] SystemState is single source of truth
- [ ] No temporary variables in control logic
- [ ] No compilation errors
- [ ] No runtime errors

### 9.2 Quality Success
- [ ] Code reduced by 100-150 lines
- [ ] Zero compiler warnings
- [ ] No memory leaks
- [ ] CPU usage <3%
- [ ] All safety tests pass
- [ ] All functional tests pass

### 9.3 Documentation Success
- [ ] REQUIREMENTS.md updated to v2.0
- [ ] PLAN.md updated to v2.0
- [ ] REFACTOR_PLAN.md complete
- [ ] All changes documented
- [ ] Rollback plan tested

---

## 10. Open Questions

### 10.1 PID Tuning
**Question**: What should be the initial PID parameters for humidity-based PTC control?

**Current Plan**: Use same PID parameters as temperature control (Kp=2.0, Ki=0.5, Kd=1.0), tune empirically during testing.

**Consideration**: Humidity may have different dynamics than temperature. May need different PID parameters.

### 10.2 Temperature Threshold Value
**Question**: What should be the default temperature threshold for fan control?

**Current Plan**: Use 60°C as default (TEMP_THRESHOLD_C = 60.0f).

**Consideration**: This value may need adjustment based on actual PTC cooling characteristics.

### 10.3 Humidity Control Range
**Question**: What should be the valid humidity control range?

**Current Plan**: 30%RH to 70%RH (HUMIDITY_MIN_PCT = 30.0f, HUMIDITY_MAX_PCT = 70.0f).

**Consideration**: This range may be too narrow or too wide depending on use case.

---

## 11. Conclusion

This refactoring plan implements a major redesign from temperature-based control to humidity-based control, with the following key changes:

1. **Unified State Management**: Single SystemState structure eliminates redundancy
2. **Humidity-Based PTC Control**: Meets user requirements for drying process
3. **Temperature Threshold Fan Control**: Eliminates complex cooldown logic, improves safety
4. **Code Simplification**: Removes 100-150 lines of redundant code
5. **Safety Maintained**: All safety interlocks preserved

The refactoring is expected to take approximately 18.5 hours and will result in a cleaner, more maintainable codebase that better meets the user's requirements.

---

**Document Version:** 2.0
**Last Updated:** 2026-03-16
**Status:** Ready for Linus Reviewer Review
**Next Steps:**
1. Linus Reviewer reviews REQUIREMENTS.md, PLAN.md, and REFACTOR_PLAN.md
2. Architect incorporates feedback
3. Developer implements changes
4. Auditor verifies implementation
5. Linus Reviewer final approval

**Related Documents:**
- [REQUIREMENTS.md](REQUIREMENTS.md) - Detailed requirements specification (v2.0)
- [PLAN.md](PLAN.md) - Implementation plan (v2.0)
- [REFACTOR_PLAN.md](REFACTOR_PLAN.md) - Refactoring plan (this document)
