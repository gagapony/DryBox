# 改进分析报告

**项目:** Smart Drying Module (智能烘干模组)
**日期:** 2026-03-12
**版本:** 1.4
**分析者:** Architect

---

## 概述

本文档分析用户提出的两个改进点，并提供详细的优化方案。

---

## 问题 1：模式控制混乱，建议用 switch case

### 1.1 当前实现问题

#### 问题描述

模式判断逻辑分散在多个地方，使用 `if` 语句，导致代码可读性差，新增模式时需要修改多处。

#### 具体问题位置

**位置 1：ControlSystem::update()** (ControlSystem.cpp:30-68)
```cpp
// Check if heater should be enabled
bool shouldHeat = (mode != MODE_LOCK) &&
                  (mode != MODE_READONLY) &&
                  featureEnabled &&
                  isHeaterEnabled();

// Heater PWM calculation
if (softStartActive) {
    // Soft start logic
} else if (shouldHeat && mode == MODE_AUTO) {
    // Normal PID control (AUTO mode)
    desiredHeaterPWM = (uint8_t)pid.compute(targetTemp, currentTemp);
} else if (shouldHeat && mode == MODE_MANUAL) {
    // Manual mode: fixed PWM
    desiredHeaterPWM = manualHeaterPWM;
}
```

**问题分析：**
- 使用 `if (shouldHeat && mode == MODE_AUTO)` 混合判断
- 模式判断和控制逻辑耦合
- 新增模式时需要在多处修改

---

**位置 2：ControlSystem::setMode()** (ControlSystem.cpp:150-159)
```cpp
void ControlSystem::setMode(OperatingMode mode) {
    ControlSystem::mode = mode;

    // Disable heater and reset states when entering LOCK or READONLY
    if (mode == MODE_LOCK || mode == MODE_READONLY) {
        enableHeater(false);
        softStartActive = false;
        coolDownActive = false;  // Stop cooldown
    }
}
```

**问题分析：**
- 只处理了 LOCK 和 READONLY 模式的特殊逻辑
- 使用 `if (mode == MODE_LOCK || mode == MODE_READONLY)` 进行模式判断
- 未来新增模式时可能需要修改这个判断

---

**位置 3：taskDisplay()** (main.cpp:197-215)
```cpp
const char* modeName;
OperatingMode mode = ControlSystem::getMode();
switch (mode) {
    case MODE_AUTO:
        modeName = MODE_NAME_AUTO;
        break;
    case MODE_MANUAL:
        modeName = MODE_NAME_MANUAL;
        break;
    case MODE_LOCK:
        modeName = MODE_NAME_LOCK;
        break;
    case MODE_READONLY:
        modeName = MODE_NAME_READONLY;
        break;
    default:
        modeName = "UNKNOWN";
}
```

**问题分析：**
- 已经使用了 `switch`，这是正确的实现
- 可以作为其他位置改进的参考

---

**位置 4：processInputEvent()** (main.cpp:67-92)
```cpp
case INPUT_MODE_PRESS:
    if (currentMode == MODE_LOCK) {
        // Handle LOCK mode
    } else {
        // Feature OFF 时只在 READONLY 和 LOCK 切换
        if (!ControlSystem::isFeatureEnabled()) {
            OperatingMode newMode = (currentMode == MODE_READONLY) ?
                                 MODE_LOCK : MODE_READONLY;
            ControlSystem::setMode(newMode);
        } else {
            // 正常循环：AUTO → MANUAL → READONLY → LOCK → AUTO
            OperatingMode newMode = (OperatingMode)((currentMode + 1) % NUM_MODES);
            ControlSystem::setMode(newMode);
        }
    }
    break;
```

**问题分析：**
- 使用嵌套 `if` 判断模式
- 逻辑复杂，可读性差

---

### 1.2 改进方案：统一使用 switch case

#### 1.2.1 改进原则

1. **统一性**：所有模式判断都使用 `switch (mode)` 结构
2. **可扩展性**：新增模式时只需在 switch 中添加 case
3. **可读性**：每个 case 明确表达该模式的行为
4. **默认处理**：使用 `default` case 处理未知模式

#### 1.2.2 改进后的代码示例

**改进 1：ControlSystem::update() 中的模式判断**

```cpp
void ControlSystem::update(float currentTemp, float targetTemp) {
    uint8_t desiredFanPWM = 0;
    uint8_t desiredHeaterPWM = 0;

    // Heater PWM calculation based on mode
    switch (mode) {
        case MODE_AUTO:
        case MODE_MANUAL:
            // Normal operation modes
            if (softStartActive) {
                // Soft start: linear ramp from 0 to target over 3 seconds
                unsigned long elapsed = millis() - softStartTime;
                if (elapsed >= SOFT_START_DURATION_MS) {
                    softStartActive = false;
                    if (mode == MODE_AUTO) {
                        desiredHeaterPWM = (uint8_t)pid.compute(targetTemp, currentTemp);
                    } else {
                        desiredHeaterPWM = manualHeaterPWM;
                    }
                } else {
                    desiredHeaterPWM = (uint8_t)((elapsed * PERCENT_MAX) / SOFT_START_DURATION_MS);
                }
            } else {
                // Normal operation
                if (featureEnabled && isHeaterEnabled()) {
                    if (mode == MODE_AUTO) {
                        desiredHeaterPWM = (uint8_t)pid.compute(targetTemp, currentTemp);
                    } else {
                        desiredHeaterPWM = manualHeaterPWM;
                    }
                }
            }
            break;

        case MODE_LOCK:
        case MODE_READONLY:
            // Safety and read-only modes: heater disabled
            desiredHeaterPWM = 0;
            break;

        default:
            // Unknown mode: safe default - heater disabled
            desiredHeaterPWM = 0;
            break;
    }

    // Fan PWM calculation with cooldown logic (unchanged)
    bool isHeating = (desiredHeaterPWM > 0);

    // Detect transition from heating to not heating
    if (wasHeating && !isHeating) {
        coolDownStartTime = millis();
        coolDownActive = true;
    }
    wasHeating = isHeating;

    // Check if cooldown period is over
    if (coolDownActive && (millis() - coolDownStartTime >= FAN_COOLDOWN_DURATION_MS)) {
        coolDownActive = false;
    }

    // Fan control logic
    switch (mode) {
        case MODE_AUTO:
        case MODE_MANUAL:
            if (isHeating) {
                desiredFanPWM = max(desiredFanPWM, FAN_MIN_PERCENT_WHILE_HEATING);
            } else if (coolDownActive) {
                desiredFanPWM = FAN_COOLDOWN_PWM_PERCENT;
            }
            break;

        case MODE_LOCK:
        case MODE_READONLY:
            // Safety and read-only modes: fan disabled (cooldown also disabled)
            desiredFanPWM = 0;
            break;

        default:
            desiredFanPWM = 0;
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

**改进说明：**
1. 使用 `switch (mode)` 替代混合的 `if` 判断
2. 明确区分不同模式的行为
3. AUTO 和 MANUAL 合并处理（逻辑相似）
4. LOCK 和 READONLY 合并处理（都是安全模式）
5. 添加 `default` case 处理未知模式（安全默认）

---

**改进 2：ControlSystem::setMode()**

```cpp
void ControlSystem::setMode(OperatingMode newMode) {
    // Handle mode transition logic
    switch (newMode) {
        case MODE_LOCK:
        case MODE_READONLY:
            // Safety and read-only modes: disable heater and reset states
            enableHeater(false);
            softStartActive = false;
            coolDownActive = false;  // Stop cooldown immediately
            break;

        case MODE_AUTO:
        case MODE_MANUAL:
            // Normal modes: no special reset needed
            // States (softStart, cooldown) continue naturally
            break;

        default:
            // Unknown mode: treat as LOCK for safety
            enableHeater(false);
            softStartActive = false;
            coolDownActive = false;
            break;
    }

    // Update mode
    mode = newMode;
}
```

**改进说明：**
1. 使用 `switch (newMode)` 替代 `if`
2. 明确每个模式转换时的状态重置行为
3. 添加 `default` case 处理未知模式

---

**改进 3：processInputEvent() 中的模式切换**

```cpp
case INPUT_MODE_PRESS:
    switch (currentMode) {
        case MODE_LOCK:
            // In LOCK mode: reset if safety cleared
            if (!SafetyGuard::isLocked()) {
                OperatingMode safeMode = SafetyGuard::getSafeMode();
                ControlSystem::setMode(safeMode);
                log("Mode restored to %s after lock", getModeName(safeMode));
            } else {
                log("Cannot exit LOCK mode - safety event active");
            }
            break;

        case MODE_READONLY:
        case MODE_AUTO:
        case MODE_MANUAL:
            // Normal mode cycling
            if (!ControlSystem::isFeatureEnabled()) {
                // Feature OFF: toggle between READONLY and LOCK only
                OperatingMode newMode = (currentMode == MODE_READONLY) ?
                                     MODE_LOCK : MODE_READONLY;
                ControlSystem::setMode(newMode);
            } else {
                // Feature ON: normal cycling (AUTO → MANUAL → READONLY → LOCK → AUTO)
                OperatingMode newMode = (OperatingMode)((currentMode + 1) % NUM_MODES);
                ControlSystem::setMode(newMode);
            }
            break;

        default:
            // Unknown mode: force to LOCK for safety
            ControlSystem::setMode(MODE_LOCK);
            break;
    }
    break;
```

**改进说明：**
1. 使用嵌套 `switch` 结构提高可读性
2. 明确每个模式的切换逻辑
3. 添加 `default` case 处理未知模式

---

### 1.3 优缺点评估

#### 优点

1. **可读性提升**：`switch` 结构更清晰地表达模式分支逻辑
2. **可扩展性**：新增模式时只需在 switch 中添加 case
3. **可维护性**：模式相关代码集中，易于理解和修改
4. **类型安全**：编译器可以对未处理的 case 发出警告（取决于编译器设置）
5. **一致性**：所有模式判断使用相同的结构

#### 缺点

1. **代码行数增加**：`switch` 结构比简单的 `if` 略长
2. **编译器差异**：部分编译器对 `switch` 的优化可能不如 `if-else`
3. **学习曲线**：初学者可能认为 `switch` 不如 `if-else` 直观

#### 性能影响

- **影响极小**：现代编译器对 `switch` 和 `if-else` 都能生成高效的跳转表或条件跳转
- **可忽略**：模式判断每 100ms 执行一次，性能影响可忽略不计

---

### 1.4 建议

**推荐使用 `switch` 结构**，理由：
1. 可读性和可维护性提升远大于代码行数的增加
2. 模式枚举值固定，`switch` 结构更自然
3. 未来扩展性更好
4. 符合项目文档中的"KISS"原则：简单直接的逻辑

---

## 问题 2：Cooldown 应该由温度决定而不是模式决定

### 2.1 当前实现问题

#### 问题描述

当前在 `ControlSystem::setMode()` 中，切换到 LOCK 或 READONLY 模式时强制停止 cooldown，这可能导致安全问题。

#### 当前实现

**ControlSystem::setMode()** (ControlSystem.cpp:150-159)
```cpp
void ControlSystem::setMode(OperatingMode mode) {
    ControlSystem::mode = mode;

    // Disable heater and reset states when entering LOCK or READONLY
    if (mode == MODE_LOCK || mode == MODE_READONLY) {
        enableHeater(false);
        softStartActive = false;
        coolDownActive = false;  // 强制停止 cooldown
    }
}
```

**ControlSystem::update()** 中的 cooldown 逻辑 (ControlSystem.cpp:79-87)
```cpp
// Fan PWM calculation with cooldown logic
bool isHeating = (desiredHeaterPWM > 0);

// Detect transition from heating to not heating
if (wasHeating && !isHeating) {
    coolDownStartTime = millis();
    coolDownActive = true;
}
wasHeating = isHeating;

// Check if cooldown period is over
if (coolDownActive && (millis() - coolDownStartTime >= FAN_COOLDOWN_DURATION_MS)) {
    coolDownActive = false;
}
```

---

### 2.2 问题分析

#### 2.2.1 当前逻辑

1. Cooldown 由 `coolDownActive` 状态控制
2. `coolDownActive` 在 `setMode()` 中被强制设置为 `false`（当切换到 LOCK/READONLY 时）
3. Cooldown 的触发条件：`wasHeating && !isHeating`（从加热到非加热的转换）
4. Cooldown 的结束条件：`millis() - coolDownStartTime >= 60000`（60秒后）

#### 2.2.2 潜在安全问题

**场景 1：加热过程中切换到 READONLY 模式**

```
时间轴：
t=0s:    开始加热（温度 30°C）
t=30s:   温度达到 50°C，PTC 发热中
t=60s:   用户切换到 READONLY 模式
         → setMode() 设置 coolDownActive = false
         → 风扇立即停止
         → PTC 仍然很热（温度可能 >60°C）
         → 没有散热风扇，PTC 温度继续上升
         → 可能损坏设备或造成安全隐患
```

**问题：**
- PTC 加热器在断电后仍有余热
- 强制停止风扇会导致热量积聚
- 可能损坏设备或造成安全隐患

---

#### 2.2.3 正确的理解

**Cooldown 的目的：**
- 保护设备和安全
- 由加热状态决定，不是由模式决定
- 基于物理需求：散热需要时间

**Cooldown 的正确逻辑：**
1. **触发**：加热停止时（`desiredHeaterPWM` 从 >0 变为 0）
2. **持续时间**：60秒
3. **强制中断条件**：
   - 系统进入 LOCK 模式（安全锁定）
   - 传感器故障
   - 用户手动干预（未来功能）

**Cooldown 不应该被中断的条件：**
- 进入 READONLY 模式（只是监控，不是安全事件）
- 切换到其他正常模式（AUTO/MANUAL）

---

### 2.3 改进方案：由加热状态决定 Cooldown

#### 2.3.1 设计原则

1. **物理优先**：Cooldown 由物理状态（温度/加热状态）决定
2. **安全优先**：只有在安全事件时才强制停止 cooldown
3. **解耦**：Cooldown 逻辑与模式逻辑解耦
4. **状态机**：使用清晰的状态机管理 cooldown

#### 2.3.2 改进后的代码

**改进 1：ControlSystem::setMode() - 移除强制停止 cooldown**

```cpp
void ControlSystem::setMode(OperatingMode newMode) {
    // Handle mode transition logic
    switch (newMode) {
        case MODE_LOCK:
            // Safety lock mode: disable heater and reset states
            // NOTE: Cooldown is allowed to continue for safety
            enableHeater(false);
            softStartActive = false;
            // Cooldown continues naturally - DO NOT force stop
            break;

        case MODE_READONLY:
            // Read-only mode: disable heater and reset soft-start
            // NOTE: Cooldown continues naturally - DO NOT force stop
            enableHeater(false);
            softStartActive = false;
            // Cooldown continues naturally - DO NOT force stop
            break;

        case MODE_AUTO:
        case MODE_MANUAL:
            // Normal modes: no special reset needed
            // States (softStart, cooldown) continue naturally
            break;

        default:
            // Unknown mode: treat as LOCK for safety
            enableHeater(false);
            softStartActive = false;
            // Cooldown continues naturally - DO NOT force stop
            break;
    }

    // Update mode
    mode = newMode;
}
```

**改进说明：**
1. 移除了 `coolDownActive = false;` 的强制设置
2. Cooldown 继续自然运行
3. 只是在 LOCK/READONLY 模式下停止加热（`desiredHeaterPWM` 变为 0）
4. Cooldown 的自然逻辑会检测到加热停止并触发散热

---

**改进 2：ControlSystem::update() - Cooldown 由加热状态控制**

```cpp
void ControlSystem::update(float currentTemp, float targetTemp) {
    uint8_t desiredFanPWM = 0;
    uint8_t desiredHeaterPWM = 0;

    // Heater PWM calculation based on mode (使用 switch，见问题 1 的改进)
    switch (mode) {
        case MODE_AUTO:
        case MODE_MANUAL:
            // Normal operation modes
            if (softStartActive) {
                // Soft start logic
                unsigned long elapsed = millis() - softStartTime;
                if (elapsed >= SOFT_START_DURATION_MS) {
                    softStartActive = false;
                    if (featureEnabled && isHeaterEnabled()) {
                        if (mode == MODE_AUTO) {
                            desiredHeaterPWM = (uint8_t)pid.compute(targetTemp, currentTemp);
                        } else {
                            desiredHeaterPWM = manualHeaterPWM;
                        }
                    }
                } else {
                    desiredHeaterPWM = (uint8_t)((elapsed * PERCENT_MAX) / SOFT_START_DURATION_MS);
                }
            } else {
                // Normal operation
                if (featureEnabled && isHeaterEnabled()) {
                    if (mode == MODE_AUTO) {
                        desiredHeaterPWM = (uint8_t)pid.compute(targetTemp, currentTemp);
                    } else {
                        desiredHeaterPWM = manualHeaterPWM;
                    }
                }
            }
            break;

        case MODE_LOCK:
        case MODE_READONLY:
            // Safety and read-only modes: heater disabled
            desiredHeaterPWM = 0;
            break;

        default:
            // Unknown mode: safe default - heater disabled
            desiredHeaterPWM = 0;
            break;
    }

    // ====================================================================
    // COOLDOWN STATE MACHINE (由加热状态决定，不由模式决定)
    // ====================================================================

    // Current heating state
    bool isHeating = (desiredHeaterPWM > 0);

    // Detect transition from heating to not heating
    if (wasHeating && !isHeating) {
        // Heating stopped - start cooldown
        coolDownStartTime = millis();
        coolDownActive = true;
    }

    // Check if cooldown period is over
    if (coolDownActive && (millis() - coolDownStartTime >= FAN_COOLDOWN_DURATION_MS)) {
        coolDownActive = false;
    }

    // Update wasHeating for next cycle
    wasHeating = isHeating;

    // ====================================================================
    // FAN CONTROL LOGIC (考虑 cooldown 状态)
    // ====================================================================

    switch (mode) {
        case MODE_AUTO:
        case MODE_MANUAL:
            // Normal modes
            if (isHeating) {
                // Minimum fan speed while heating
                desiredFanPWM = max(desiredFanPWM, FAN_MIN_PERCENT_WHILE_HEATING);
            } else if (coolDownActive) {
                // Cooldown fan speed
                desiredFanPWM = FAN_COOLDOWN_PWM_PERCENT;
            }
            // else: desiredFanPWM = 0 (no heating, no cooldown)
            break;

        case MODE_LOCK:
            // Safety lock mode
            // Heater is disabled (desiredHeaterPWM = 0)
            // Cooldown continues if was previously heating
            if (coolDownActive) {
                desiredFanPWM = FAN_COOLDOWN_PWM_PERCENT;
            } else {
                desiredFanPWM = 0;
            }
            break;

        case MODE_READONLY:
            // Read-only mode
            // Heater is disabled (desiredHeaterPWM = 0)
            // Cooldown continues if was previously heating
            if (coolDownActive) {
                desiredFanPWM = FAN_COOLDOWN_PWM_PERCENT;
            } else {
                desiredFanPWM = 0;
            }
            break;

        default:
            // Unknown mode: safe default
            desiredFanPWM = 0;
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

**改进说明：**
1. Cooldown 状态机独立于模式切换逻辑
2. `wasHeating && !isHeating` 触发 cooldown（从加热到非加热的转换）
3. Cooldown 持续 60 秒后自动结束
4. 风扇控制逻辑考虑 cooldown 状态（在 LOCK 和 READONLY 模式下也生效）
5. 只有当 cooldown 自然结束后风扇才停止

---

### 2.4 安全影响评估

#### 2.4.1 改进前（当前实现）

**问题场景：**
```
1. 温度 30°C，加热器开始工作
2. 30秒后，温度达到 55°C，PTC 发热中
3. 用户切换到 READONLY 模式
4. setMode() 设置 coolDownActive = false
5. 风扇立即停止
6. PTC 仍然很热（温度 >55°C）
7. 没有风扇散热，热量积聚
8. 可能损坏设备或造成安全隐患
```

**安全风险：**
- 🔴 **高**：PTC 过热损坏设备
- 🔴 **高**：热量积聚可能引发火灾风险
- 🔴 **高**：不符合安全设计原则

---

#### 2.4.2 改进后

**改进后场景：**
```
1. 温度 30°C，加热器开始工作
2. 30秒后，温度达到 55°C，PTC 发热中
3. 用户切换到 READONLY 模式
4. setMode() 不强制停止 cooldown
5. 加热器关闭（desiredHeaterPWM = 0）
6. Cooldown 状态机检测到加热停止，启动 cooldown
7. 风扇在 70% PWM 运行 60 秒
8. PTC 散热，温度下降
9. 60秒后，cooldown 自然结束，风扇停止
10. 安全，设备正常
```

**安全提升：**
- ✅ **安全**：PTC 散热正常
- ✅ **安全**：热量散逸，无积聚
- ✅ **安全**：符合安全设计原则
- ✅ **安全**：LOCK 模式下也允许 cooldown（双重保险）

---

### 2.5 特殊情况处理

#### 2.5.1 LOCK 模式下的 Cooldown

**问题：** LOCK 模式是否应该允许 cooldown？

**分析：**
- LOCK 模式是安全锁定，但不是紧急停机
- 如果在加热过程中进入 LOCK 模式，PTC 仍然有热量
- 应该允许 cooldown 继续运行

**结论：** LOCK 模式下应该允许 cooldown

---

#### 2.5.2 传感器故障时的 Cooldown

**问题：** 传感器故障时是否应该强制停止 cooldown？

**分析：**
- 传感器故障是安全事件
- SafetyGuard 会触发 LOCK 模式
- 根据上面的分析，LOCK 模式允许 cooldown
- 因此传感器故障时也应该允许 cooldown

**结论：** 传感器故障时不强制停止 cooldown（由自然逻辑处理）

---

#### 2.5.3 READONLY 模式下的 Cooldown

**问题：** 用户观点：READONLY 模式下应该继续 cooldown

**分析：**
- READONLY 模式是监控模式，不是安全锁定
- 用户明确要求 cooldown 继续
- 这也符合物理安全原则

**结论：** READONLY 模式下继续 cooldown

---

### 2.6 优缺点评估

#### 优点

1. **安全性提升**：避免 PTC 过热损坏设备
2. **符合物理原理**：Cooldown 由加热状态决定，更合理
3. **解耦**：Cooldown 逻辑与模式逻辑解耦，更清晰
4. **一致的用户体验**：用户期望的行为（散热 60 秒）

#### 缺点

1. **风扇运行时间延长**：即使在 READONLY 模式下，风扇也可能运行
2. **能耗增加**：风扇需要额外运行 60 秒
3. **噪音影响**：风扇运行期间有噪音

#### 评估结论

**推荐改进**，理由：
1. 安全性提升远大于能耗增加
2. 符合物理安全和用户期望
3. 风扇运行 60 秒的能耗和噪音影响可忽略
4. 错误的设计会导致设备损坏，损失更大

---

## 综合改进方案

### 3.1 同时应用两个改进

将问题 1 的 switch case 改进和问题 2 的 cooldown 改进同时应用：

**完整的 ControlSystem::update() 实现：**

```cpp
void ControlSystem::update(float currentTemp, float targetTemp) {
    uint8_t desiredFanPWM = 0;
    uint8_t desiredHeaterPWM = 0;

    // ====================================================================
    // HEATER CONTROL (使用 switch case)
    // ====================================================================

    switch (mode) {
        case MODE_AUTO:
        case MODE_MANUAL:
            // Normal operation modes
            if (softStartActive) {
                // Soft start: linear ramp from 0 to target over 3 seconds
                unsigned long elapsed = millis() - softStartTime;
                if (elapsed >= SOFT_START_DURATION_MS) {
                    softStartActive = false;
                    if (featureEnabled && isHeaterEnabled()) {
                        if (mode == MODE_AUTO) {
                            desiredHeaterPWM = (uint8_t)pid.compute(targetTemp, currentTemp);
                        } else {
                            desiredHeaterPWM = manualHeaterPWM;
                        }
                    }
                } else {
                    desiredHeaterPWM = (uint8_t)((elapsed * PERCENT_MAX) / SOFT_START_DURATION_MS);
                }
            } else {
                // Normal operation
                if (featureEnabled && isHeaterEnabled()) {
                    if (mode == MODE_AUTO) {
                        desiredHeaterPWM = (uint8_t)pid.compute(targetTemp, currentTemp);
                    } else {
                        desiredHeaterPWM = manualHeaterPWM;
                    }
                }
            }
            break;

        case MODE_LOCK:
        case MODE_READONLY:
            // Safety and read-only modes: heater disabled
            desiredHeaterPWM = 0;
            break;

        default:
            // Unknown mode: safe default - heater disabled
            desiredHeaterPWM = 0;
            break;
    }

    // ====================================================================
    // COOLDOWN STATE MACHINE (由加热状态决定，不由模式决定)
    // ====================================================================

    // Current heating state
    bool isHeating = (desiredHeaterPWM > 0);

    // Detect transition from heating to not heating
    if (wasHeating && !isHeating) {
        // Heating stopped - start cooldown
        coolDownStartTime = millis();
        coolDownActive = true;
    }

    // Check if cooldown period is over
    if (coolDownActive && (millis() - coolDownStartTime >= FAN_COOLDOWN_DURATION_MS)) {
        coolDownActive = false;
    }

    // Update wasHeating for next cycle
    wasHeating = isHeating;

    // ====================================================================
    // FAN CONTROL LOGIC (使用 switch case，考虑 cooldown)
    // ====================================================================

    switch (mode) {
        case MODE_AUTO:
        case MODE_MANUAL:
            // Normal modes
            if (isHeating) {
                // Minimum fan speed while heating
                desiredFanPWM = max(desiredFanPWM, FAN_MIN_PERCENT_WHILE_HEATING);
            } else if (coolDownActive) {
                // Cooldown fan speed
                desiredFanPWM = FAN_COOLDOWN_PWM_PERCENT;
            }
            // else: desiredFanPWM = 0 (no heating, no cooldown)
            break;

        case MODE_LOCK:
        case MODE_READONLY:
            // Safety and read-only modes
            // Heater is disabled (desiredHeaterPWM = 0)
            // Cooldown continues if was previously heating
            if (coolDownActive) {
                desiredFanPWM = FAN_COOLDOWN_PWM_PERCENT;
            } else {
                desiredFanPWM = 0;
            }
            break;

        default:
            // Unknown mode: safe default
            desiredFanPWM = 0;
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

**完整的 ControlSystem::setMode() 实现：**

```cpp
void ControlSystem::setMode(OperatingMode newMode) {
    // Handle mode transition logic
    switch (newMode) {
        case MODE_LOCK:
            // Safety lock mode: disable heater and reset soft-start
            enableHeater(false);
            softStartActive = false;
            // Cooldown continues naturally - DO NOT force stop
            break;

        case MODE_READONLY:
            // Read-only mode: disable heater and reset soft-start
            enableHeater(false);
            softStartActive = false;
            // Cooldown continues naturally - DO NOT force stop
            break;

        case MODE_AUTO:
        case MODE_MANUAL:
            // Normal modes: no special reset needed
            // States (soft-start, cooldown) continue naturally
            break;

        default:
            // Unknown mode: treat as LOCK for safety
            enableHeater(false);
            softStartActive = false;
            // Cooldown continues naturally - DO NOT force stop
            break;
    }

    // Update mode
    mode = newMode;
}
```

---

### 3.2 代码行数对比

| 函数 | 改前行数 | 改进行数 | 增加行数 |
|------|---------|---------|---------|
| ControlSystem::update() | ~75 | ~95 | +20 |
| ControlSystem::setMode() | ~10 | ~25 | +15 |
| processInputEvent() | ~25 | ~35 | +10 |
| **总计** | **~110** | **~155** | **+45** |

**说明：**
- 代码行数增加约 45 行（~40%）
- 可读性和可维护性显著提升
- 安全性大幅提升（问题 2）

---

## 实施计划

### 4.1 实施步骤

1. **更新 REQUIREMENTS.md**
   - 添加改进分析文档引用
   - 更新 FR-3.3.3：说明 cooldown 由加热状态决定
   - 更新 SR-4.3.1：风扇安全逻辑说明

2. **更新 PLAN.md**
   - 更新 Task 3.2：ControlSystem 模块实现
   - 使用改进后的代码示例
   - 添加改进说明

3. **Linus Reviewer 审查**
   - 提交改进方案供 Linus Reviewer 审查
   - 根据反馈进行修改

4. **Developer 实施**
   - Developer 根据改进方案修改代码
   - 更新相关测试用例

5. **Auditor 验证**
   - Auditor 运行静态检查
   - Auditor 验证逻辑正确性

---

## 总结

### 问题 1：模式控制混乱，建议用 switch case

**结论：推荐使用 `switch` 结构**

- ✅ 可读性提升
- ✅ 可扩展性提升
- ✅ 可维护性提升
- ✅ 符合 KISS 原则
- ⚠️ 代码行数略有增加（可接受）

---

### 问题 2：Cooldown 应该由温度决定而不是模式决定

**结论：推荐改进**

- ✅ 安全性大幅提升
- ✅ 符合物理安全原则
- ✅ 符合用户期望
- ⚠️ 风扇运行时间延长（可接受）
- ⚠️ 能耗略有增加（可忽略）

---

### 综合评估

**两个改进都应该实施**

1. 问题 1 提升代码质量和可维护性
2. 问题 2 提升系统安全性和可靠性
3. 两个改进相互独立，可以同时实施
4. 改进后的代码更清晰、更安全、更易维护

---

**文档版本:** 1.4
**最后更新:** 2026-03-12
**状态:** 待 Linus Reviewer 审查
