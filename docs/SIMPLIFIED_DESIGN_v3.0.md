# SIMPLIFIED_DESIGN_v3.0.md - 简化架构设计文档

**项目:** Smart Drying Module (智能烘干模组)
**MCU:** ESP32-C3
**日期:** 2026-03-16
**版本:** v3.0
**状态:** 待审核

---

## 1. 架构变更概览

### 1.1 主要变更

**删除模块：**
- ❌ **SafetyGuard** - 独立的安全检查模块

**简化控制流程：**
- ✅ 风扇阈值保护 (60°C)
- ✅ PID 温控限制 (30-50°C)
- ✅ 软启动机制 (3秒)

**保留保护机制：**
- ✅ 风扇温度阈值 (TEMP_THRESHOLD_C = 60°C)
- ✅ PTC 输出限制 (0-100%)
- ✅ 软启动 (0-100% 线性增加)

### 1.2 变更理由

**用户决策：**

1. **风扇温度阈值 60°C 足够**
   - 风扇在温度 >60°C 时自动启动
   - 风扇 PID 控制快速降温
   - 实际运行温度保持在 50-60°C 范围内

2. **PID 温控防止过热**
   - PTC 控制温度范围：30-50°C
   - PID 控制器有输出限制
   - 目标温度远低于风扇阈值

3. **测试阶段简化代码**
   - 专注于功能验证
   - 避免过度保护掩盖问题
   - 等测试数据充足后再添加必要机制

---

## 2. 架构设计

### 2.1 模块结构（简化后）

```
┌─────────────────────────────────────────────────────────────────┐
│                        Smart Drying Module                       │
│                           (ESP32-C3)                             │
└─────────────────────────────────────────────────────────────────┘
                                │
        ┌───────────────────────┼───────────────────────┐
        │                       │                       │
        ▼                       ▼                       ▼
┌──────────────┐       ┌──────────────┐       ┌──────────────┐
│   Drivers    │       │   Control    │       │   Services   │
├──────────────┤       ├──────────────┤       ├──────────────┤
│ • I2CDriver  │──────▶│ • ControlSys │◀──────│ • DisplayMgr │
│ • SHT30Drivr │       │ • PIDCtrl    │       │ • InputHdlr  │
│ • PWMDriver  │──────▶│              │       │ • NetworkMgr │
│ • ButtonDrvr │       └──────────────┘       └──────────────┘
└──────────────┘               │
                                ▼
                        ┌──────────────┐
                        │ SystemState  │
                        │ (Unified)    │
                        └──────────────┘
```

### 2.2 删除的 SafetyGuard 模块

**原 SafetyGuard 模块功能：**
- ❌ 超温检查 (>75°C)
- ❌ 传感器故障检查（5次失败）
- ❌ 传感器超出范围检查
- ❌ 温升测试失败检查
- ❌ 锁定机制（MODE_LOCK/READONLY）

**替代保护机制：**
- ✅ 风扇阈值 (60°C) - 内置于 ControlSystem
- ✅ PID 输出限制 - 内置于 ControlSystem
- ✅ 软启动 - 内置于 ControlSystem

---

## 3. 控制流程（简化）

### 3.1 主控制循环

```
┌─────────────────────────────────────────────────────────────────┐
│                    Control Loop (100ms)                          │
└─────────────────────────────────────────────────────────────────┘
                           │
                           ▼
                ┌──────────────────────┐
                │  Read Sensors        │
                │  (Temp, Humidity)    │
                └──────────────────────┘
                           │
                           ▼
                ┌──────────────────────┐
                │  Update SystemState  │
                │  (Atomically)        │
                └──────────────────────┘
                           │
                           ▼
                ┌──────────────────────┐
                │  PTC Control Logic   │
                │  (Based on Mode)     │
                │  - AUTO: Humidity PID│
                │  - MANUAL: ON/OFF   │
                │  - READONLY: OFF     │
                └──────────────────────┘
                           │
                           ▼
                ┌──────────────────────┐
                │  Fan Control Logic   │
                │  (Temperature Thresh)│
                │  1. Temp > 60°C?     │
                │  2. PTC > 0?         │
                │  3. PID Control      │
                └──────────────────────┘
                           │
                           ▼
                ┌──────────────────────┐
                │  Apply PWM Outputs   │
                │  (PTC, Fan)         │
                └──────────────────────┘
                           │
                           ▼
                ┌──────────────────────┐
                │  Process Inputs      │
                │  (Buttons)          │
                └──────────────────────┘
```

### 3.2 风扇保护逻辑

**简化后的风扇控制：**

```cpp
uint8_t ControlSystem::computeFanPWM(const SystemState& state) {
    uint8_t desiredFanPWM = 0;

    // Safety: Temperature threshold interlock
    if (state.currentTemp > TEMP_THRESHOLD_C) {  // 60°C
        float tempError = state.currentTemp - TEMP_THRESHOLD_C;
        desiredFanPWM = (uint8_t)fanPID.compute(tempError, 0);
        // Apply minimum for threshold interlock
        if (desiredFanPWM < FAN_MIN_PERCENT_TEMP_THRESHOLD) {  // 50%
            desiredFanPWM = FAN_MIN_PERCENT_TEMP_THRESHOLD;
        }
    }
    // Safety: PTC-Fan interlock
    else if (state.ptcPWM > 0) {
        float tempError = state.currentTemp;  // Higher temp = higher fan
        desiredFanPWM = (uint8_t)fanPID.compute(tempError, 0);
        // Apply minimum for PTC interlock
        if (desiredFanPWM < FAN_MIN_PERCENT_PTC_ACTIVE) {  // 70%
            desiredFanPWM = FAN_MIN_PERCENT_PTC_ACTIVE;
        }
    }
    // Normal operation: Fan off
    else {
        desiredFanPWM = 0;
    }

    return desiredFanPWM;
}
```

**保护机制说明：**
1. **温度阈值保护**：温度 >60°C 时，风扇强制启动（最小 50%）
2. **PTC-Fan 联锁**：PTC 工作时，风扇强制运行（最小 70%）
3. **PID 控制**：风扇转速根据温度误差动态调整

---

## 4. SystemState 结构（简化）

### 4.1 字段变化

**删除的字段：**
```cpp
// DELETE
SafetyEvent lastSafetyEvent;  // Last safety event
bool safetyLocked;       // Safety lock active flag
```

**保留的字段：**
```cpp
struct SystemState {
    // Sensor readings
    float currentTemp;        // Current temperature (°C)
    float currentHumidity;    // Current humidity (%RH)

    // Control targets (user-adjustable)
    float targetHumidity;     // Target humidity threshold (%RH)
    float targetTemp;         // Target temperature for PTC (°C)
    float tempThreshold;      // Fan temperature threshold (°C)

    // PTC heater state
    OperatingMode mode;       // Operating mode (AUTO/MANUAL/READONLY)
    uint8_t ptcPWM;          // PTC heater PWM (0-100)
    bool ptcEnabled;         // PTC heater enabled flag

    // Fan state
    uint8_t fanPWM;          // Fan PWM (0-100)

    // Feature switch
    bool featureEnabled;     // Feature switch state

    // Network state
    bool wifiConnected;      // WiFi connection status
    bool mqttConnected;     // MQTT connection status

    // Feature switch state tracking
    OperatingMode modeBeforeReadOnly;  // Mode before READONLY (for restore)
};
```

---

## 5. 任务设计

### 5.1 FreeRTOS 任务（无变化）

| 任务 | 周期 | 优先级 | 栈大小 | 说明 |
|------|------|--------|--------|------|
| taskControl | 100ms | 5 | 4096 | 主控制循环 |
| taskNetwork | 异步 | 3 | 8192 | WiFi/MQTT |
| taskDisplay | 500ms | 2 | 4096 | OLED 显示 |

### 5.2 taskControl（简化）

**删除的逻辑：**
- ❌ SafetyGuard::check() 调用
- ❌ SafetyGuard::getLastEvent()
- ❌ SafetyGuard::isLocked()
- ❌ 安全锁定处理

**简化后的流程：**
1. 读取传感器（温度、湿度）
2. 更新 SystemState
3. 处理按钮输入
4. 运行控制循环（PTC + Fan）
5. 应用 PWM 输出

---

## 6. 测试阶段安全策略

### 6.1 当前策略（测试阶段）

**原则：**
- 代码简洁优先
- 依赖固有保护机制
- 收集运行数据
- 等测试结果

**保护机制：**
1. **风扇阈值 (60°C)**
   - 温度 >60°C 时，风扇强制启动
   - 最小风扇转速 50%
   - PID 快速降温

2. **PID 温控限制**
   - PTC 目标温度：30-50°C
   - PID 输出范围：0-100%
   - 软启动：3秒线性增加

3. **传感器有效性检查**
   - 传感器读数范围：-10°C ~ 85°C, 0% ~ 100%RH
   - 超出范围视为无效读数
   - 内置于 SHT30Driver

### 6.2 监控指标

**温度监控：**
- 正常运行温度范围：40-55°C
- 风扇启动阈值：60°C
- 警告阈值：65°C（可选日志）
- 临界阈值：70°C（可选强制关断）

**PID 性能监控：**
- PTC 输出 PWM：0-100%
- 风扇输出 PWM：0-100%
- 温度控制精度：±2°C
- 湿度控制精度：±5%RH

### 6.3 可选的未来增强

**根据测试数据，可以添加：**

1. **简单超温保护（在 ControlSystem 内部）**
   ```cpp
   if (state.currentTemp > 65.0f) {  // 5°C margin above threshold
       state.ptcPWM = 0;
       log("Overtemp protection: temp %.1f°C > 65°C", state.currentTemp);
   }
   ```

2. **传感器故障检测（在 SHT30Driver 内部）**
   - 连续失败计数
   - 自动恢复尝试

3. **温度上升速率监控**
   - 监控每分钟温度上升
   - 如果上升过快，降低 PTC 输出

---

## 7. 代码复杂度对比

### 7.1 文件统计

| 指标 | v2.0 (带 SafetyGuard) | v3.0 (简化) | 减少 |
|------|----------------------|------------|------|
| 头文件数 | 15 | 13 | -13% |
| 源文件数 | 14 | 12 | -14% |
| 总行数 | ~2000 | ~1700 | -15% |

### 7.2 SafetyGuard 模块复杂度

| 指标 | 值 |
|------|-----|
| SafetyGuard.h 行数 | ~70 |
| SafetyGuard.cpp 行数 | ~200 |
| SafetyGuard 公共方法数 | 8 |
| SafetyGuard 私有方法数 | 1 |
| SafetyGuard 静态变量数 | 10 |

**删除后简化：**
- 减少约 270 行代码
- 减少 8 个公共接口
- 减少 10 个静态变量（简化线程安全）
- 删除复杂的锁定逻辑

### 7.3 跨文件依赖减少

**删除的依赖关系：**
```
main.cpp          → SafetyGuard ✓ DELETE
ControlSystem.h   → SafetyGuard ✓ DELETE
ControlSystem.cpp → SafetyGuard ✓ DELETE
NetworkManager.cpp→ SafetyGuard ✓ DELETE
```

**简化后的依赖图：**
```
main.cpp
  ├── I2CDriver
  ├── SHT30Driver
  ├── PWMDriver
  ├── ButtonDriver
  ├── DisplayManager
  ├── ControlSystem
  ├── InputHandler
  └── NetworkManager

ControlSystem
  ├── PIDController
  └── config.h

NetworkManager
  ├── ControlSystem
  └── config.h
```

---

## 8. 风险评估

### 8.1 风险分析

| 风险 | 影响 | 概率 | 缓解措施 |
|------|------|------|----------|
| 温度失控（>70°C） | 高 | 低 | 风扇阈值保护 + 监控 |
| 传感器故障 | 中 | 低 | SHT30Driver 内置重试 |
| PID 不稳定 | 中 | 低 | 调优 PID 参数 |
| 软启动失败 | 低 | 低 | 软启动超时检测 |

### 8.2 缓解措施

**温度失控：**
- 监控温度曲线，记录最大温度
- 如果温度 >65°C，记录警告日志
- 必要时在 ControlSystem 中添加简单超温保护

**传感器故障：**
- SHT30Driver 内置错误检测
- 传感器读数有效性检查
- 定期记录传感器状态

**PID 不稳定：**
- 测试不同 PID 参数组合
- 记录 PID 输出和温度响应
- 根据测试数据调整参数

---

## 9. 回滚计划

### 9.1 回滚触发条件

**如果出现以下情况，考虑回滚：**
- 温度超过 65°C（连续 5 次读取）
- PTC 输出超过 90%（连续 10 次读取）
- 风扇失效（温度持续上升）
- 传感器频繁故障

### 9.2 回滚步骤

1. **恢复 SafetyGuard 模块**
   - 恢复 `SafetyGuard.h` 和 `SafetyGuard.cpp`
   - 恢复 `config.h` 中的安全常量

2. **恢复集成点**
   - 恢复 `main.cpp` 中的 SafetyGuard 调用
   - 恢复 `ControlSystem.h/.cpp` 中的安全状态字段
   - 恢复 `NetworkManager.cpp` 中的安全事件发布

3. **重新测试**
   - 验证 SafetyGuard 功能正常
   - 验证温度保护机制
   - 验证传感器故障检测

---

## 10. 下一步行动

### 10.1 Linus Reviewer 审核

**等待审核：**
- [ ] DELETE_SAFETYGUARD_PLAN.md
- [ ] SIMPLIFIED_DESIGN_v3.0.md

**审核重点：**
- 简化后的架构是否合理
- 保留的保护机制是否足够
- 风险评估是否准确
- 回滚计划是否可行

### 10.2 Developer 执行

**审核通过后：**
1. 按照计划删除 SafetyGuard
2. 修改相关文件
3. 编译验证
4. 运行测试
5. 收集运行数据

---

**文档版本:** v3.0
**最后更新:** 2026-03-16
**状态:** 待 Linus Reviewer 审核
