# REFACTOR_TASK_LOOP_LOCK.md

## Issue Description

Refactor taskControl loop to simplify locking strategy and eliminate redundant temporary variables.

---

## Problem 1: Lock Scope Selection

### Current Implementation (v3.2)
- Lock is implemented in `getState()` and `setState()` methods
- Each call to these methods acquires/releases lock separately
- Multiple critical sections in taskControl

### Requirements
User explicitly requested: **"锁放在 task loop 的上面和下面就好"** (Lock at the top and bottom of task loop)

### Decision: **Plan A** ✅
- Lock scope: **Top and bottom of taskControl loop**
- Single critical section per iteration
- Simpler than current implementation

**Rationale:**
- User explicitly specified this approach
- One critical section is simpler than multiple
- Prevents intermediate state exposure to other tasks

---

## Problem 2: Temp/Humidity Variables

### Current Implementation
```cpp
void taskControl(void* pvParameters) {
    for (;;) {
        float temp, humidity;  // Two temporary variables
        SHT30Driver::readTemperatureHumidity(temp, humidity);
        ControlSystem::updateSensorReadings(temp, humidity);  // Internal method call

        // ... other logic ...

        ControlSystem::runControlCycle();  // Internally calls getState() + setState()
    }
}
```

### Requirements
- **Eliminate** the two temporary variables `temp` and `humidity`
- Use `SystemState state = ControlSystem::getState()` directly
- Write back with `ControlSystem::setState(state)` once

---

## Proposed Changes

### 1. Update taskControl Loop (Plan A)

**Before:**
```cpp
void taskControl(void* pvParameters) {
    for (;;) {
        float temp, humidity;
        SHT30Driver::readTemperatureHumidity(temp, humidity);
        ControlSystem::updateSensorReadings(temp, humidity);

        InputEvent inputEvent = InputHandler::getEvent();
        if (inputEvent != INPUT_NONE) {
            InputHandler::processEvent(inputEvent);
            InputHandler::clearEvent();
        }

        ControlSystem::runControlCycle();

        esp_task_wdt_reset();
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(TASK_PERIOD_CONTROL_MS));
    }
}
```

**After:**
```cpp
void taskControl(void* pvParameters) {
    for (;;) {
        // === Critical Section Start (get state) ===
        SystemState state = ControlSystem::getState();
        // === Critical Section End ===

        // Read sensor directly into state members (no temp variables)
        bool sensorOK = SHT30Driver::readTemperatureHumidity(state.currentTemp, state.currentHumidity);

        // Handle input (outside critical section - no blocking I/O)
        InputEvent inputEvent = InputHandler::getEvent();
        if (inputEvent != INPUT_NONE) {
            InputHandler::processEvent(inputEvent);
            InputHandler::clearEvent();
        }

        // Run control cycle (may need to be reworked to use 'state' parameter)
        // TODO: runControlCycle() currently calls getState() + setState() internally
        //       Need to decide: rework runControlCycle() or inline logic here

        // === Critical Section Start (set state) ===
        ControlSystem::setState(state);
        // === Critical Section End ===

        // Watchdog and delay (always outside critical section)
        esp_task_wdt_reset();
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(TASK_PERIOD_CONTROL_MS));
    }
}
```

### 2. Key Considerations

**Critical Section Boundaries:**
- **Top:** `SystemState state = ControlSystem::getState()` - brief lock to copy state
- **Bottom:** `ControlSystem::setState(state)` - brief lock to write back state
- **Middle:** All logic (sensor reads, input handling, control computation) is **OUTSIDE** critical section

**Why Outside Critical Section:**
- Sensor I/O (`SHT30Driver::readTemperatureHumidity`) can block
- Input processing (`InputHandler::processEvent`) may take time
- Control computation is pure function, doesn't need lock
- Keeps critical section as short as possible (best practice)

**Important Constraint:**
- Never call blocking functions inside critical section
- Never call `delay()` or `vTaskDelay()` inside critical section
- Keep lock acquisition time minimal (microseconds, not milliseconds)

---

## Impact Analysis

### Affected Files
- `src/main.cpp` - taskControl function
- `src/ControlSystem.cpp` - runControlCycle() may need rework

### Breaking Changes
- **runControlCycle()** currently calls `getState()` + `setState()` internally
- With new lock scheme, calling `runControlCycle()` would create **additional** locks (nested critical sections)
- **Two options:**
  1. Rework `runControlCycle()` to take `SystemState&` as parameter (no internal locks)
  2. Inline the control logic into `taskControl()` (eliminate runControlCycle)

**Recommendation:** Option 1 - Rework `runControlCycle()` to use parameter-based API

### Proposed runControlCycle() Signature Change

**Before:**
```cpp
void ControlSystem::runControlCycle();  // Uses getState() + setState() internally
```

**After:**
```cpp
void ControlSystem::runControlCycle(SystemState& state);  // Operates on passed state
```

---

## Implementation Checklist

- [ ] **Phase 1: Document Review**
  - [ ] Linus Reviewer approves this REFACTOR_TASK_LOOP_LOCK.md

- [ ] **Phase 2: Architect Rework**
  - [ ] Update PLAN.md with lock scope details
  - [ ] Specify runControlCycle() signature change
  - [ ] Document critical section boundaries

- [ ] **Phase 3: Developer Implementation**
  - [ ] Modify `ControlSystem::runControlCycle(SystemState& state)` signature
  - [ ] Remove internal `getState()` / `setState()` calls from runControlCycle
  - [ ] Update `taskControl()` loop in main.cpp
  - [ ] Remove temporary `temp, humidity` variables
  - [ ] Test compilation

- [ ] **Phase 4: Auditor Verification**
  - [ ] Run static_check
  - [ ] Run logic_verify
  - [ ] Verify no nested critical sections
  - [ ] Verify no blocking calls in critical section

---

## Questions for Linus Reviewer

1. **runControlCycle() Rework:** Should we modify runControlCycle() to accept `SystemState&` parameter, or inline the logic into taskControl()?

2. **Control Computation Placement:** Where should the PID computation (currently in runControlCycle) live - in taskControl (middle section) or keep it in runControlCycle?

3. **Other Tasks:** taskNetwork and taskDisplay currently call `getState()` - should they remain unchanged (fine-grained locking) or adopt the same pattern?

---

## Version History

- **v3.3 (Proposed)** - Simplified lock scope, unified taskControl loop
- **v3.2 (Current)** - Lock in getState/setState methods
