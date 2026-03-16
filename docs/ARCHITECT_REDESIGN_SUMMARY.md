# [ARCHITECT] Concurrency Architecture Redesign - v2.1

## Status: ✅ REDESIGNED

---

## Solution Selection

**Chosen Approach:** Option C - Hybrid Scheme

- **Read operations:** Return copies (thread-safe)
- **Write operations:** Through setter methods with lock protection
- **Control operations:** Copy-Compute-Writeback pattern

---

## Redesign Summary

### 1. ControlSystem API Redesign

#### Removed Methods (Design Flaws)
- ❌ `void update(SystemState& state)` - Accepted external state, violated encapsulation
- ❌ `const SystemState& getState()` - Returned unsafe reference with released lock

#### New/Modified Methods

**Read Methods (Copy-Based, Thread-Safe):**
- ✅ `SystemState getState()` - Returns safe copy (no dangling reference)
- ✅ `void getSensorReadings(float& temp, float& humidity)` - Get sensor values safely
- ✅ `float getTargetHumidity() const` - Added const qualifier
- ✅ `uint8_t getPTCPWM() const` - Added const qualifier
- ✅ `uint8_t getFanPWM() const` - Added const qualifier
- ✅ `OperatingMode getMode() const` - Added const qualifier
- ✅ `bool isPTCEnabled() const` - Added const qualifier
- ✅ `bool isFeatureEnabled() const` - Added const qualifier
- ✅ `bool isSoftStartActive() const` - Added const qualifier

**Write Methods (Atomic Operations):**
- ✅ `void updateSensorReadings(float temp, float humidity)` - Atomic sensor update
- ✅ `void updateSafetyState(SafetyEvent event, bool locked)` - Atomic safety update
- ✅ `void updateNetworkState(bool wifi, bool mqtt)` - Atomic network update
- ✅ `void setTargetHumidity(float humidityPct)` - Already exists, kept
- ✅ `void setMode(OperatingMode newMode)` - Already exists, kept
- ✅ `void enablePTC(bool enable)` - Already exists, kept
- ✅ `void setFeatureEnabled(bool enabled)` - Already exists, kept

**Control Method:**
- ✅ `void runControlCycle()` - Copy-Compute-Writeback pattern:
  1. Copy state locally (brief lock)
  2. Compute control outputs (no lock)
  3. Write back atomically (brief lock)
  4. Apply PWM (outside lock)

**Private Methods:**
- ✅ `uint8_t computePTCPWM(const SystemState& state)` - Pure function, no side effects
- ✅ `uint8_t computeFanPWM(const SystemState& state)` - Pure function, no side effects

### 2. SafetyGuard API Change

**Before:**
```cpp
void SafetyGuard::check(const SystemState& state, bool sensorOK);
```

**After:**
```cpp
void SafetyGuard::check(float temp, float humidity, bool sensorOK);
```

**Rationale:** Eliminates dependency on external state reference. SafetyGuard now retrieves PTC PWM internally via `ControlSystem::getPTCPWM()`.

### 3. main.cpp Refactoring

#### Before (Broken - Data Races)
```cpp
// taskControl
SystemState& state = const_cast<SystemState&>(ControlSystem::getState()); // ❌ DANGEROUS
bool sensorOK = SHT30Driver::readTemperatureHumidity(state.currentTemp, state.currentHumidity); // ❌ No lock
SafetyGuard::check(state, sensorOK); // ❌ External state
state.lastSafetyEvent = SafetyGuard::getLastEvent(); // ❌ Direct member access
ControlSystem::update(state); // ❌ External state

// taskNetwork
SystemState& state = const_cast<SystemState&>(ControlSystem::getState()); // ❌ DANGEROUS
state.wifiConnected = NetworkManager::isConnected(); // ❌ No lock
NetworkManager::publishState(state); // ❌ Unsafe reference

// taskDisplay
SystemState& state = const_cast<SystemState&>(ControlSystem::getState()); // ❌ DANGEROUS
DisplayManager::update(state, modeName); // ❌ Unsafe reference
```

#### After (Fixed - Safe API)
```cpp
// taskControl
float temp, humidity;
bool sensorOK = SHT30Driver::readTemperatureHumidity(temp, humidity); // ✅ Local variables
ControlSystem::updateSensorReadings(temp, humidity); // ✅ Atomic update
SafetyGuard::check(temp, humidity, sensorOK); // ✅ Updated signature
ControlSystem::updateSafetyState(lastEvent, safetyLocked); // ✅ Atomic update
ControlSystem::runControlCycle(); // ✅ Internal state, no parameters

// taskNetwork
bool wifiConnected = NetworkManager::isConnected();
ControlSystem::updateNetworkState(wifiConnected, mqttConnected); // ✅ Atomic update
SystemState state = ControlSystem::getState(); // ✅ Safe copy
NetworkManager::publishState(state); // ✅ Using copy

// taskDisplay
SystemState state = ControlSystem::getState(); // ✅ Safe copy
DisplayManager::update(state, modeName); // ✅ Using copy
```

---

## Key Design Principles

1. **Encapsulation:** ControlSystem owns and manages all state internally
2. **Thread-Safe Access:** All state access goes through protected methods
3. **No External References:** Never expose internal state references
4. **Atomic Operations:** Read-Modify-Write as single transaction
5. **Copy-Based Returns:** `getState()` returns copy (no dangling references)

---

## Verification Checklist

- [x] No `const_cast` in main.cpp ✓
- [x] No external state references ✓
- [x] All state access through protected methods ✓
- [x] Copy-based `getState()` - no dangling references ✓
- [x] Atomic read-modify-write operations ✓
- [x] All modifications have lock protection ✓
- [x] SafetyGuard API updated ✓
- [x] ControlSystem `update()` removed ✓
- [x] All getters marked `const` ✓

---

## Performance Analysis

### Overhead
- **State copy:** ~40 bytes, negligible
- **Lock duration:** Microseconds (very short)
- **Critical section count:** Increased slightly

### Trade-offs
- **More code:** Better encapsulation
- **Slightly more locks:** Better safety
- **Copy overhead:** Negligible for small state

**Conclusion:** Worth it for critical system safety.

---

## Files Modified

1. `src/ControlSystem.h` - API redesign
2. `src/ControlSystem.cpp` - Implementation updates
3. `src/SafetyGuard.h` - API signature change
4. `src/SafetyGuard.cpp` - Implementation update
5. `src/main.cpp` - Complete refactor (no more const_cast)

---

## Next Steps

**Waiting for Linus Reviewer approval.**

If approved → Developer phase.
If rejected → Architect reworks based on feedback.
