# 🔴 CRITICAL ISSUES FOUND

**Date:** 2026-03-13  
**Severity:** 🔴 CRITICAL - Hardware Safety Risk

---

## Issue 1: FAN PID Control Logic ERROR

**Symptom:** Board running at 40°C, feeling hot but not heating properly

**Root Cause Analysis:**

Current code in ControlSystem.cpp:
```cpp
// PID control for AUTO/MANUAL modes
if (isHeating) {
    // PID control: Higher temperature = Higher fan speed
    // Use currentTemp as input, 0 as setpoint
    uint8_t pidFanPWM = (uint8_t)fanPID.compute(0, currentTemp);
    
    // Minimum fan speed while heating (safety requirement)
    desiredFanPWM = max(pidFanPWM, (uint8_t)FAN_MIN_PERCENT_WHILE_HEATING);  // 70% minimum
}
```

**Critical Error:**
- PID setpoint is `0` (always)
- PID input is `currentTemp` (actual temperature)
- This means: Higher temp = Higher fan speed, but NOT "heat to target"
- When target is 30°C, current is 40°C:
  - PID input = 40, setpoint = 0
  - PID output = FAN_PID_KP × (40 - 0) = 1.5 × 40 = 60%
  - But system should be HEATING to reach 30°C!
- The PID is running in REVERSE!

**Why Board is 40°C:**
- If target is 30°C and current is 40°C, system should heat up
- But reversed PID logic treats 40°C as "above target" and stops heating
- The PID logic is fundamentally WRONG!

**Correct Implementation:**
```cpp
// Temperature-error based PID control
float tempError = targetTemp - currentTemp;

if (isHeating || coolDownActive) {
    // Use temperature error as PID input, setpoint = 0
    // Positive error = need to heat, negative error = need to cool
    uint8_t pidFanPWM = (uint8_t)fanPID.compute(0, tempError);
    
    // Minimum fan speed while heating (safety requirement)
    if (isHeating) {
        desiredFanPWM = max(pidFanPWM, (uint8_t)FAN_MIN_PERCENT_WHILE_HEATING);
    } else if (coolDownActive) {
        // Cooldown: Full PID control
        desiredFanPWM = (uint8_t)fanPID.compute(0, tempError);
    }
}
```

**File to Fix:** `src/ControlSystem.cpp`

**Lines to Change:**
- Line ~76 (in AUTO/MANUAL case): Change PID input from `currentTemp` to `tempError = targetTemp - currentTemp`
- Line ~76: Change PID compute from `fanPID.compute(0, currentTemp)` to `fanPID.compute(0, tempError)`

**Impact:** Without this fix, the system will NOT heat properly to reach target temperature.

---

## Issue 2: Serial Warning "global_pointer$ at ?"

**Possible Causes:**
1. Buffer overflow in NetworkManager (JSON serialization)
2. Array out-of-bounds access
3. Illegal pointer usage
4. Stack overflow in tasks

**Investigation Needed:**
- Check all `snprintf` calls for buffer size
- Check all string concatenation for buffer bounds
- Check array access indices
- Check stack sizes for tasks (4KB may be insufficient)

**Quick Fixes:**
1. Add buffer size validation before `snprintf`:
```cpp
char buffer[128];
snprintf(buffer, sizeof(buffer), "...");
```

2. Use safe string copy:
```cpp
char buffer[128];
strncpy(buffer, source, sizeof(buffer) - 1);
buffer[sizeof(buffer) - 1] = '\0';
```

3. Increase task stack sizes if needed:
```ini
# platformio.ini
[env:esp32-c3]
build_flags = ...
-DCONFIG_TASK_CONTROL_STACK_SIZE=8192
-DCONFIG_TASK_NETWORK_STACK_SIZE=10240
```

**Files to Check:**
- `src/NetworkManager.cpp` - JSON serialization buffers
- `src/DisplayManager.cpp` - OLED display buffers
- `src/SafetyGuard.cpp` - String operations

---

## Priority

**Issue 1:** 🔴 CRITICAL (System cannot heat properly - hardware is fine)
**Issue 2:** 🔴 HIGH (Potential memory corruption or crash)

---

## Immediate Actions

1. **STOP USE** - Do not run this firmware until Issue 1 is fixed!
2. **Issue 1 Fix:** Update ControlSystem.cpp with correct PID logic
3. **Issue 2 Fix:** Audit all buffer operations and fix potential overflows

---

**Testing Plan After Fixes:**

1. Set target to 30°C
2. Verify system heats up to 30°C (PID should drive fan higher)
3. Verify system cools down when target lowered
4. Check serial logs for "global_pointer" warnings

---

**Expected Behavior After Fix:**

| Current Temp | Target Temp | Expected Fan Speed |
|--------------|-------------|-------------------|
| 25°C | 30°C | Low (~30-40%) |
| 30°C | 30°C | Min (70% while heating) |
| 35°C | 30°C | Medium (~50-60%) |
| 40°C | 30°C | High (~70-100%) |

---

**Status:** 🔴 CRITICAL - Firmware has serious bugs preventing proper operation
