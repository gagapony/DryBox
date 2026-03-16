# Concurrency Architecture Redesign - v2.1

## Current Issues (Critical Flaws)

### Issue 1: `getState()` Returns Unsafe Reference
```cpp
const SystemState& ControlSystem::getState() {
    portENTER_CRITICAL(&stateMutex);
    const SystemState& stateRef = state;
    portEXIT_CRITICAL(&stateMutex);
    return stateRef;  // ← DANGEROUS: Lock released, reference points to unprotected data!
}
```

**Problem:** The lock is released before the reference is returned. The caller holds a reference to data that is no longer protected.

### Issue 2: `update(SystemState& state)` Accepts External State
```cpp
void ControlSystem::update(SystemState& state) {
    // ... modifies state ...
    state.ptcPWM = desiredPTCPWM;
    state.fanPWM = desiredFanPWM;
}
```

**Problem:** Method accepts external state reference instead of using internal state. Violates encapsulation.

### Issue 3: `const_cast` in main.cpp (All Three Tasks)
```cpp
SystemState& state = const_cast<SystemState&>(ControlSystem::getState());
state.currentTemp = temp;      // ← No lock protection!
state.currentHumidity = humidity;  // ← Data race!
```

**Problem:** Direct member access without locks causes data races between tasks.

---

## Solution: Hybrid Approach (Option C)

### Design Principles

1. **Encapsulation:** ControlSystem owns and manages all state internally
2. **Thread-Safe Access:** All state access goes through protected methods
3. **Read-Modify-Write:** Single transaction for modifications
4. **No External References:** Never expose internal state references

### API Redesign

#### Public Read Methods (Return Copies - Thread-Safe)

```cpp
// Get full state snapshot (copy-based, safe)
SystemState ControlSystem::getState() const;

// Get individual values (copy-based, safe)
float ControlSystem::getCurrentTemp() const;
float ControlSystem::getCurrentHumidity() const;
uint8_t ControlSystem::getPTCPWM() const;
uint8_t ControlSystem::getFanPWM() const;
OperatingMode ControlSystem::getMode() const;
bool ControlSystem::isPTCEnabled() const;
// ... other getters
```

#### Public Write Methods (Protected with Locks)

```cpp
// Update sensor readings (atomic operation)
void ControlSystem::updateSensorReadings(float temp, float humidity);

// Update safety state (atomic operation)
void ControlSystem::updateSafetyState(SafetyEvent event, bool locked);

// Update network state (atomic operation)
void ControlSystem::updateNetworkState(bool wifi, bool mqtt);

// Set target humidity (already exists, add const)
void ControlSystem::setTargetHumidity(float humidityPct);

// Set mode (already exists)
void ControlSystem::setMode(OperatingMode newMode);

// Enable/disable PTC (already exists)
void ControlSystem::enablePTC(bool enable);
```

#### Public Control Methods (No External State)

```cpp
// Run control cycle (uses internal state, no parameters)
void ControlSystem::runControlCycle();
```

---

## Implementation Details

### ControlSystem.cpp Changes

#### 1. Fix `getState()` - Return Copy Instead of Reference

```cpp
SystemState ControlSystem::getState() const {
    portENTER_CRITICAL(&stateMutex);
    SystemState copy = state;  // Copy entire state
    portEXIT_CRITICAL(&stateMutex);
    return copy;  // Return safe copy
}
```

#### 2. Remove `update(SystemState& state)` Method

**DELETE THIS METHOD ENTIRELY.**

#### 3. Add New Safe Update Methods

```cpp
void ControlSystem::updateSensorReadings(float temp, float humidity) {
    portENTER_CRITICAL(&stateMutex);
    state.currentTemp = temp;
    state.currentHumidity = humidity;
    portEXIT_CRITICAL(&stateMutex);
}

void ControlSystem::updateSafetyState(SafetyEvent event, bool locked) {
    portENTER_CRITICAL(&stateMutex);
    state.lastSafetyEvent = event;
    state.safetyLocked = locked;
    portEXIT_CRITICAL(&stateMutex);
}

void ControlSystem::updateNetworkState(bool wifi, bool mqtt) {
    portENTER_CRITICAL(&stateMutex);
    state.wifiConnected = wifi;
    state.mqttConnected = mqtt;
    portEXIT_CRITICAL(&stateMutex);
}
```

#### 4. Add `runControlCycle()` Method

```cpp
void ControlSystem::runControlCycle() {
    portENTER_CRITICAL(&stateMutex);
    // Work on local copy
    SystemState localState = state;
    portEXIT_CRITICAL(&stateMutex);

    // Compute control outputs (no lock needed)
    uint8_t desiredPTCPWM = computePTCPWM(localState);
    uint8_t desiredFanPWM = computeFanPWM(localState);

    // Write back atomically
    portENTER_CRITICAL(&stateMutex);
    state.ptcPWM = desiredPTCPWM;
    state.fanPWM = desiredFanPWM;
    portEXIT_CRITICAL(&stateMutex);

    // Apply PWM (outside lock)
    PWMDriver::setPTCPWM(state.ptcPWM);
    PWMDriver::setFanPWM(state.fanPWM);
}
```

#### 5. Extract Control Logic to Private Methods

```cpp
// Extract from updatePTCControl/updateFanControl
static uint8_t computePTCPWM(const SystemState& state);
static uint8_t computeFanPWM(const SystemState& state);
```

---

## main.cpp Refactoring

### BEFORE (Broken - const_cast + data races)

```cpp
void taskControl(void* pvParameters) {
    // DANGEROUS: Get reference, lock released immediately
    SystemState& state = const_cast<SystemState&>(ControlSystem::getState());

    for (;;) {
        // DANGEROUS: No lock protection
        bool sensorOK = SHT30Driver::readTemperatureHumidity(
            state.currentTemp,
            state.currentHumidity
        );

        // DANGEROUS: Direct member access
        state.lastSafetyEvent = SafetyGuard::getLastEvent();
        state.safetyLocked = SafetyGuard::isLocked();

        // DANGEROUS: Pass external state
        ControlSystem::update(state);
        // ...
    }
}
```

### AFTER (Fixed - Safe API, No const_cast)

```cpp
void taskControl(void* pvParameters) {
    esp_task_wdt_add(NULL);
    TickType_t lastWakeTime = xTaskGetTickCount();

    log("Task Control started");

    for (;;) {
        // 1. Read sensor (local variables)
        float temp, humidity;
        bool sensorOK = SHT30Driver::readTemperatureHumidity(temp, humidity);

        // 2. Update sensor readings atomically
        ControlSystem::updateSensorReadings(temp, humidity);

        // 3. Check safety
        SafetyGuard::check(temp, humidity, sensorOK);
        SafetyEvent lastEvent = SafetyGuard::getLastEvent();
        bool safetyLocked = SafetyGuard::isLocked();

        if (safetyLocked) {
            ControlSystem::enablePTC(false);
            PWMDriver::setPTCPWM(0);
            log("Safety lock active: %s", SafetyGuard::getEventName(lastEvent));
        }

        // 4. Update safety state atomically
        ControlSystem::updateSafetyState(lastEvent, safetyLocked);

        // 5. Handle input
        InputEvent inputEvent = InputHandler::getEvent();
        if (inputEvent != INPUT_NONE) {
            processInputEvent(inputEvent);
            InputHandler::clearEvent();
        }

        // 6. Run control cycle (internal state, no parameters)
        ControlSystem::runControlCycle();

        // 7. Feed watchdog
        esp_task_wdt_reset();

        // 8. Wait for next period
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(TASK_PERIOD_CONTROL_MS));
    }
}
```

### TaskNetwork - Fixed

```cpp
void taskNetwork(void* pvParameters) {
    esp_task_wdt_add(NULL);
    log("Task Network started");

    static unsigned long lastStatePublish = 0;

    for (;;) {
        // 1. Update network manager
        NetworkManager::update();

        // 2. Get network state
        bool wifiConnected = NetworkManager::isConnected();
        bool mqttConnected = NetworkManager::isMQTTConnected();

        // 3. Update network state atomically
        ControlSystem::updateNetworkState(wifiConnected, mqttConnected);

        // 4. Publish state if needed
        unsigned long now = millis();
        if (now - lastStatePublish >= TASK_PERIOD_REPORT_MS) {
            // Get safe copy
            SystemState state = ControlSystem::getState();
            NetworkManager::publishState(state);
            lastStatePublish = now;
        }

        // 5. Feed watchdog
        esp_task_wdt_reset();

        vTaskDelay(pdMS_TO_TICKS(DELAY_100_MS));
    }
}
```

### TaskDisplay - Fixed

```cpp
void taskDisplay(void* pvParameters) {
    esp_task_wdt_add(NULL);
    TickType_t lastWakeTime = xTaskGetTickCount();

    log("Task Display started");

    for (;;) {
        // 1. Get safe snapshot
        SystemState state = ControlSystem::getState();

        // 2. Get mode name
        const char* modeName;
        switch (state.mode) {
            case MODE_AUTO:    modeName = MODE_NAME_AUTO; break;
            case MODE_MANUAL:  modeName = MODE_NAME_MANUAL; break;
            case MODE_LOCK:    modeName = MODE_NAME_LOCK; break;
            case MODE_READONLY:modeName = MODE_NAME_READONLY; break;
            default:           modeName = "UNKNOWN";
        }

        // 3. Update display (using snapshot)
        DisplayManager::update(state, modeName);

        // 4. Feed watchdog
        esp_task_wdt_reset();

        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(TASK_PERIOD_DISPLAY_MS));
    }
}
```

---

## SafetyGuard API Change

The `check()` method needs to change signature (no SystemState parameter):

```cpp
// BEFORE
void SafetyGuard::check(SystemState& state, bool sensorOK);

// AFTER
void SafetyGuard::check(float temp, float humidity, bool sensorOK);
```

This eliminates the need for ControlSystem to expose internal state to SafetyGuard.

---

## Summary of Changes

### ControlSystem.h
- [ ] Change `getState()` return type from `const SystemState&` to `SystemState`
- [ ] Remove `update(SystemState& state)` method entirely
- [ ] Add `updateSensorReadings(float temp, float humidity)`
- [ ] Add `updateSafetyState(SafetyEvent event, bool locked)`
- [ ] Add `updateNetworkState(bool wifi, bool mqtt)`
- [ ] Add `runControlCycle()` (no parameters)
- [ ] Add private `computePTCPWM(const SystemState& state)`
- [ ] Add private `computeFanPWM(const SystemState& state)`
- [ ] Mark all getters as `const`

### ControlSystem.cpp
- [ ] Fix `getState()` to return copy instead of reference
- [ ] Delete `update(SystemState& state)` implementation
- [ ] Implement new update methods with lock protection
- [ ] Implement `runControlCycle()` with copy-compute-writeback pattern
- [ ] Extract control logic to `computePTCPWM()` and `computeFanPWM()`

### SafetyGuard.h/cpp
- [ ] Change `check(SystemState& state, ...)` to `check(float temp, float humidity, ...)`

### main.cpp
- [ ] Remove ALL `const_cast` usages
- [ ] Use `updateSensorReadings()` instead of direct member access
- [ ] Use `updateSafetyState()` instead of direct member access
- [ ] Use `updateNetworkState()` instead of direct member access
- [ ] Replace `ControlSystem::update(state)` with `ControlSystem::runControlCycle()`
- [ ] Get state snapshots safely: `SystemState state = ControlSystem::getState()`

---

## Verification

After implementation:

1. **No `const_cast` in main.cpp** ✓
2. **No external state references** ✓
3. **All state access through protected methods** ✓
4. **Copy-based `getState()` - no dangling references** ✓
5. **Atomic read-modify-write operations** ✓
6. **All modifications have lock protection** ✓

---

## Performance Considerations

- **State copy overhead:** SystemState is small (~40 bytes), negligible copy cost
- **Lock duration:** Very short (microseconds)
- **Critical section count:** Increased slightly, but better encapsulation

Trade-off: **Slightly more code** for **much better safety**. Worth it for critical system.
