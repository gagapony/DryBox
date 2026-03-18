# Fan PID Control Analysis

**Date:** 2026-03-12
**Project:** Smart Drying Module
**Author:** Architect Subagent

---

## 1. Problem Statement

### Current Fan Logic (Fixed PWM)
```cpp
if (isHeating) {
    desiredFanPWM = max(desiredFanPWM, FAN_MIN_PERCENT_WHILE_HEATING);  // 固定 70%
} else if (coolDownActive) {
    desiredFanPWM = FAN_COOLDOWN_PWM_PERCENT;  // 固定 70%
}
```

**Issues:**
- Fixed 70% regardless of temperature
- No adaptive control based on thermal load
- Cannot respond to rapid temperature rise
- May overcool or undercool in different conditions

### User Requirement
- "温度越高转速越高" (Higher temperature = higher fan speed)
- Use PID control for adaptive fan regulation
- Replace fixed logic

---

## 2. Analysis of User-Provided PID Logic

### User's Proposed Implementation
```cpp
static PIDController fanPID(FAN_KP, FAN_KI, FAN_KD, 0, 100);

if (isHeating || coolDownActive) {
    float tempError = targetTemp - currentTemp;
    desiredFanPWM = (uint8_t)fanPID.compute(0, tempError);
    if (isHeating) {
        desiredFanPWM = max(desiredFanPWM, FAN_MIN_PERCENT_WHILE_HEATING);
    }
}
```

### Mathematical Analysis

**PID Compute:**
```cpp
float PIDController::compute(float setpoint, float input) {
    float error = setpoint - input;
    // ...
    float output = P + ki * integral + D;
    return output;
}
```

**User's Logic:**
```
tempError = targetTemp - currentTemp
fanPID.compute(0, tempError) → PID error = 0 - tempError = -(targetTemp - currentTemp) = currentTemp - targetTemp
```

**Behavior:**
- When currentTemp < targetTemp: PID error < 0 → Output < 0 → Fan PWM = 0 (clamped)
- When currentTemp > targetTemp: PID error > 0 → Output > 0 → Fan PWM increases
- When currentTemp = targetTemp: PID error = 0 → Output = 0 → Fan PWM = 0

**Problem:** This logic ONLY activates fan when temperature exceeds target. This is **not** what's needed for a drying box during active heating.

---

## 3. Physical Analysis of Fan Control in Drying Box

### System Characteristics

**PTC Heater Behavior:**
- Self-regulating: Resistance increases with temperature
- Generates heat continuously when powered
- Requires active cooling to prevent overheating
- Heat output depends on fan airflow (convection)

**Drying Box Thermodynamics:**
```
[PTC Heater] → [Air Inside Box] → [Items to Dry] → [Air Out]
     ↑                    ↓
[Fan] ←───────────────────┘
```

**Heat Transfer:**
- Convection: Fan moves hot air over items
- Radiation: PTC emits infrared heat
- Conduction: Heat transfers through air

### Fan Speed Impact

| Fan Speed | Convection | Heat Distribution | PTC Temperature | Energy Efficiency |
|-----------|------------|-------------------|-----------------|-------------------|
| Low (30%) | Poor       | Uneven            | Higher (risk)   | Lower (stagnant) |
| Medium (50-70%) | Good   | Good              | Safe            | Good |
| High (90-100%) | Excellent | Excellent        | Cooler | Lower (more air) |

### Temperature vs Fan Speed Relationship

**During Heating (Active Phase):**
```
Temperature  |  Fan Speed Reason
-------------|------------------
30-40°C      |  40-50% (Low heat, moderate convection)
40-50°C      |  50-60% (Moderate heat, good convection)
50-60°C      |  60-70% (High heat, strong convection)
60-70°C      |  70-80% (Very high heat, strong cooling)
70-75°C      |  80-100% (Critical, maximum cooling)
```

**During Cooling (Cooldown Phase):**
```
Temperature  |  Fan Speed Reason
-------------|------------------
70°C+        |  100% (Maximum cooling)
60-70°C      |  90% (High cooling)
50-60°C      |  70% (Moderate cooling)
40-50°C      |  50% (Low cooling)
<40°C        |  0% (No cooling needed)
```

---

## 4. Alternative PID Control Strategies

### Strategy 1: Temperature-Proportional Control (RECOMMENDED)

**Logic:**
```cpp
// Use current temperature as input, 0 as setpoint
// Higher temperature → Higher fan speed
desiredFanPWM = (uint8_t)fanPID.compute(0, currentTemp);
```

**PID Parameters:**
- Setpoint = 0 (baseline)
- Input = currentTemp
- Higher input = Higher output

**Tuning:**
```cpp
#define FAN_PID_KP    1.5f   // Proportional: temp × 1.5
#define FAN_PID_KI    0.0f   // Integral: Not needed (no steady-state error)
#define FAN_PID_KD    0.2f   // Derivative: Dampen rapid changes
```

**Expected Behavior (理论值):**
- At 30°C: PWM ≈ 30 × 1.5 = 45%
- At 50°C: PWM ≈ 50 × 1.5 = 75%
- At 70°C: PWM ≈ 70 × 1.5 = 100% (clamped)

**预期误差范围:**
由于理论值基于 Kp=1.5 计算，实际 PTC 加热器的热响应特性可能导致以下误差：
- 温度响应时间：实际风扇响应可能比理论慢 200-500ms（取决于风扇加速特性）
- PWM 误差：±10-15%（受 PTC 加热器功率波动、环境温度影响）
- 稳态误差：接近目标温度（±1°C）时，风扇可能持续在 100%（需要 Kd 调节）
- 期望行为表的值为计算值，而非实测值，实际值需要通过测试验证

**重要提示：**
- 当前 Kp=1.5 为理论推导值，未经过实际 PTC 加热器测试验证
- 实际调优需要在不同温度范围（30/50/70°C）进行多次测试
- 如果发现实际风扇速度与理论值偏差较大，需要调整 Kp 参数

**Pros:**
- Simple and intuitive
- Direct relationship: temp ↑ → fan ↑
- Fast response to temperature changes
- No integral windup

**Cons:**
- May not adapt to different target temperatures
- Fan speed depends on absolute temperature, not thermal load

---

### Strategy 2: Temperature Error-Based Control (Alternative)

**Logic:**
```cpp
// Use temperature error relative to target
// tempError = targetTemp - currentTemp (how far from target)
// We want: higher temp → higher fan speed
// So we invert: fanError = currentTemp - TEMP_MIN_C
desiredFanPWM = (uint8_t)fanPID.compute(0, currentTemp - TEMP_MIN_C);
```

**PID Parameters:**
```cpp
#define FAN_PID_KP    2.0f   // Proportional gain
#define FAN_PID_KI    0.0f   // Integral: Not needed
#define FAN_PID_KD    0.3f   // Derivative: Smooth response
```

**Pros:**
- Relative to minimum operating temperature (30°C)
- More stable across different targets

**Cons:**
- More complex logic
- Same temperature at different targets = different fan speed

---

### Strategy 3: Hybrid: Proportional + Minimum Threshold

**Logic:**
```cpp
// Calculate proportional fan speed based on temperature
float tempRatio = (currentTemp - TEMP_MIN_C) / (TEMP_MAX_C - TEMP_MIN_C);
tempRatio = constrain(tempRatio, 0.0f, 1.0f);

// Map temperature ratio to fan PWM
uint8_t proportionalPWM = FAN_MIN_PERCENT_WHILE_HEATING +
                          (100 - FAN_MIN_PERCENT_WHILE_HEATING) * tempRatio;

// Apply minimum during heating
if (isHeating) {
    desiredFanPWM = max(proportionalPWM, FAN_MIN_PERCENT_WHILE_HEATING);
} else if (coolDownActive) {
    desiredFanPWM = proportionalPWM;
}
```

**Pros:**
- Very predictable and linear relationship
- Easy to tune (no PID)
- Guaranteed minimum during heating
- Simple to understand and debug

**Cons:**
- Not adaptive (no PID feedback)
- May overshoot or undershoot in edge cases

---

## 5. Recommended Implementation

### Chosen Strategy: Temperature-Proportional Control (PID-based)

**Reasoning:**
1. User requirement: "温度越高转速越高" (Higher temp = Higher fan speed)
2. Physical reality: Higher temperature = Higher heat load = Higher fan speed
3. PID provides smooth, responsive control
4. Simple to implement and understand
5. Consistent with heating PID pattern

### Implementation Details

**config.h Additions:**
```cpp
// ============================================================================
// FAN PID CONSTANTS
// ============================================================================

#define FAN_PID_KP                 1.5f   // Proportional gain
#define FAN_PID_KI                 0.0f   // Integral gain (not needed)
#define FAN_PID_KD                 0.2f   // Derivative gain (dampening)
#define FAN_PID_OUTPUT_MIN         0
#define FAN_PID_OUTPUT_MAX         100
```

**ControlSystem.h Additions:**
```cpp
private:
    static PIDController fanPID;  // Fan PID controller
```

**ControlSystem.cpp Implementation:**
```cpp
PIDController ControlSystem::fanPID(FAN_PID_KP, FAN_PID_KI, FAN_PID_KD,
                                    FAN_PID_OUTPUT_MIN, FAN_PID_OUTPUT_MAX);
```

**ControlSystem::update() Fan Logic:**
```cpp
// ====================================================================
// FAN CONTROL LOGIC (使用 PID 控制)
// ====================================================================

switch (mode) {
    case MODE_AUTO:
    case MODE_MANUAL:
        // Normal modes
        if (isHeating) {
            // PID control: Higher temperature = Higher fan speed
            // Use currentTemp as input, 0 as setpoint
            uint8_t pidFanPWM = (uint8_t)fanPID.compute(0, currentTemp);

            // Minimum fan speed while heating
            desiredFanPWM = max(pidFanPWM, FAN_MIN_PERCENT_WHILE_HEATING);
        } else if (coolDownActive) {
            // Cooldown: Full PID control (no minimum)
            desiredFanPWM = (uint8_t)fanPID.compute(0, currentTemp);
        }
        break;

    case MODE_LOCK:
    case MODE_READONLY:
        // Safety and read-only modes
        if (coolDownActive) {
            // Cooldown continues with PID
            desiredFanPWM = (uint8_t)fanPID.compute(0, currentTemp);
        } else {
            desiredFanPWM = 0;
        }
        break;

    default:
        desiredFanPWM = 0;
        break;
}
```

---

## 6. Advantages and Disadvantages

### Advantages (Pros)

1. **Adaptive Control**: Fan speed adjusts automatically based on actual temperature
2. **Energy Efficiency**: Lower fan speed at lower temperatures (less power consumption)
3. **Better Heat Distribution**: Faster fan at higher temps = better convection
4. **PTC Protection**: Higher fan speed at high temps prevents PTC overheating
5. **Smooth Response**: PID provides smooth transitions, not abrupt changes
6. **Predictable Behavior**: Linear relationship between temp and fan speed
7. **Consistent with Heating PID**: Same PID pattern as heater control

### Disadvantages (Cons)

1. **Complexity**: Adds PID controller complexity (tuning, debugging)
2. **Parameter Tuning**: Need to tune Kp, Ki, Kd for optimal performance
3. **Potential Instability**: If poorly tuned, fan speed may oscillate
4. **Fixed Relationship**: Doesn't account for external factors (humidity, ambient temp)
5. **Calibration Dependency**: May need different tuning for different PTC heaters
6. **Testing Overhead**: Requires extensive testing to validate behavior

### Comparison with Fixed 70%

| Aspect | Fixed 70% | PID Fan Control |
|--------|-----------|-----------------|
| Simplicity | ⭐⭐⭐⭐⭐ | ⭐⭐⭐ |
| Energy Efficiency | ⭐⭐⭐ | ⭐⭐⭐⭐⭐ |
| Temperature Response | ⭐⭐ | ⭐⭐⭐⭐⭐ |
| PTC Safety | ⭐⭐⭐ | ⭐⭐⭐⭐⭐ |
| Heat Distribution | ⭐⭐⭐ | ⭐⭐⭐⭐ |
| Predictability | ⭐⭐⭐⭐⭐ | ⭐⭐⭐⭐ |
| Tuning Required | None | Yes |
| Debugging Complexity | Low | Medium |

---

## 7. Tuning Guidelines

### Initial Parameters
```cpp
#define FAN_PID_KP    1.5f
#define FAN_PID_KI    0.0f
#define FAN_PID_KD    0.2f
```

### Tuning Process

1. **Start with P-only (Kp only):**
   - Set Ki = 0, Kd = 0
   - Adjust Kp until fan speed matches temperature (higher temp = higher PWM)
   - Expected: Kp ≈ 1.5 (for 0-75°C range to 0-100% PWM)

2. **Add Derivative (Kd):**
   - Start with Kd = 0.1-0.3
   - Increases stability, reduces oscillation
   - Too high Kd = sluggish response

3. **Integral (Ki):**
   - **NOT RECOMMENDED** for fan control
   - Why: No steady-state error (fan doesn't need to maintain a specific temp)
   - Keep Ki = 0

### Expected Results

| Temperature | Expected PWM (Kp=1.5) | Min Limit | Final PWM |
|-------------|----------------------|-----------|-----------|
| 30°C        | 45%                  | 70%       | 70%       |
| 40°C        | 60%                  | 70%       | 70%       |
| 50°C        | 75%                  | 70%       | 75%       |
| 60°C        | 90%                  | 70%       | 90%       |
| 70°C        | 105% (clamped)       | 70%       | 100%      |

### 详细调优步骤

**步骤 1: 设置初始参数**
```
Kp=1.5, Ki=0, Kd=0
```

**步骤 2: 在 50°C 测量风扇响应速度**
- 启动加热，等待温度达到 50°C 稳态
- 观察风扇 PWM 是否在 70-80% 范围内
- 记录温度上升时风扇加速的响应时间（从 70% 到目标 PWM 的时间）

**步骤 3: 调整 Kp 以改善响应速度**
- 如果温度上升时风扇加速慢（响应时间 >1 秒）→ 增加 Kp（如 2.0）
- 如果风扇速度波动大或振荡 → 降低 Kp（如 1.2）
- 重复步骤 2 验证调整效果

**步骤 4: 测试不同温度范围**
- 在 30°C 测试：风扇应保持 70%（最小限制）
- 在 50°C 测试：风扇 PWM 应在 70-80% 范围
- 在 70°C 测试：风扇 PWM 应接近 100%

**步骤 5: 调整 Kd 以减少过冲**
- 如果接近目标温度（±1°C）时风扇仍持续 100% → 增加 Kd（如 0.3-0.5）
- Kd 的作用是平滑温度骤降时的风扇响应，避免风机突然全速运行
- Kd 过高会导致响应迟缓，Kd 过低则无法有效阻尼

**步骤 6: 验证振荡检测**
- 如果风扇出现周期性加速减速（振荡）→ 降低 Kp 或增加 Kd
- 振荡周期通常在 2-5 秒之间，可通过串口日志观察 PWM 波形

**步骤 7: 与加热器 PID 的交互影响测试**
- 同时启用加热器 PID 和风扇 PID
- 观察系统稳态是否稳定（温度在 ±1°C 范围内波动）
- 如果发现两个 PID 相互干扰导致振荡，需要分别调整参数

**首次实现建议:**
- 建议初始使用 Kd=0（仅比例控制）
- Kd=0 时仅使用比例控制（P 控制），简化调优过程
- 仅在发现风扇速度波动过大时才启用 Kd（如 0.1-0.3）

---

## 8. Testing Strategy

### Test Cases

**TC-FAN-001: PID Response**
- Set target to 50°C, wait for steady state
- Verify fan PWM ≈ 75% at 50°C
- Increase target to 60°C, verify fan PWM increases

**TC-FAN-002: Minimum Limit**
- Set target to 30°C (lowest)
- Verify fan PWM ≥ 70% during heating

**TC-FAN-003: Maximum Limit**
- Set target to 75°C (highest)
- Verify fan PWM ≤ 100%

**TC-FAN-004: Cooldown Behavior**
- Heat to 70°C, then stop heating
- Verify fan speed decreases smoothly during cooldown

**TC-FAN-005: Rapid Temperature Rise**
- Simulate rapid temperature rise (PTC override)
- Verify fan speed increases quickly to compensate

---

### 实际测试验收标准

**TC-018: 风扇 PID 在 50°C 稳态测试**
- 测试条件：设置目标温度 50°C，等待温度稳定（至少 5 分钟）
- 验收标准：风扇 PWM 应在 70-80% 范围内
- 验收标准：温度波动应在 ±1°C 范围内
- 失败条件：PWM 低于 70% 或高于 80%，或温度波动超过 ±1°C

**TC-019: 风扇 PID 平滑加速测试**
- 测试条件：温度从 30°C 升至 70°C（设置目标 70°C）
- 验收标准：风扇应平滑加速，无突变
- 验收标准：PWM 变化率应 <10% 每次控制周期（100ms）
- 失败条件：出现 PWM 突变（单次变化 >15%）或明显振荡

**TC-020: 接近目标温度时的风扇速度测试**
- 测试条件：目标温度 55°C，当温度接近目标（±1°C，即 54-56°C）时
- 验收标准：风扇速度不应持续 100%（应逐渐降低）
- 验收标准：如果风扇持续 100%，需要增加 Kd 或降低 Kp
- 失败条件：在 54-56°C 范围内风扇持续 100% 超过 30 秒

**TC-021: 振荡检测和处理测试**
- 测试条件：在不同温度（30/50/70°C）下运行系统，观察风扇行为
- 验收标准：不应出现周期性加速减速（振荡）
- 验收标准：如果检测到振荡（PWM 周期性波动 >10%），需要调整 Kd 或降低 Kp
- 失败条件：检测到振荡周期 >5 秒且幅度 >10%

---

## 9. Conclusion

**Recommendation:** Implement temperature-proportional PID fan control

**Rationale:**
- Meets user requirement ("温度越高转速越高")
- Physically sound (higher temp = higher cooling demand)
- Energy efficient (lower fan speed at lower temps)
- Better PTC protection (higher fan speed at high temps)
- Consistent with existing heating PID architecture
- Acceptable complexity increase

**Risk Assessment:**
- Complexity: Medium (requires tuning)
- Stability: High (Ki=0 reduces instability risk)
- Testing: Medium (requires new test cases)

**Next Steps:**
1. ✅ Document requirements (REQUIREMENTS.md)
2. ✅ Document implementation plan (PLAN.md)
3. ✅ Define constants (config.h)
4. ⬜ Developer implements ControlSystem changes
5. ⬜ Tuning and testing
6. ⬜ Linus Reviewer validation

---

**Document Status:** Complete
**Ready for Linus Reviewer:** Yes
**Ready for Developer:** Yes
