# DELETE_SAFETYGUARD_PLAN.md - SafetyGuard 删除计划

**项目:** Smart Drying Module (智能烘干模组)
**日期:** 2026-03-16
**版本:** v3.0
**状态:** 待审核

---

## 1. 决策依据

### 1.1 删除理由

**用户决策：**

1. **风扇温度阈值 60°C** - 系统不会超过 60°C
   - 风扇在温度 >60°C 时自动启动
   - 风扇 PID 控制会快速降温
   - 实际运行温度保持在 50-60°C 范围内

2. **PID 温控** - PTC 不会无限加热
   - PTC 控制温度范围：30-50°C (targetTemp)
   - PID 控制器有积分上限和输出限制
   - 软启动机制防止突然加热

3. **测试阶段再加保护层** - 先保持代码简洁
   - 当前阶段专注于功能验证
   - 过度保护可能掩盖实际问题
   - 等测试数据充足后再添加必要的安全机制

### 1.2 保留的保护机制

**风扇温度阈值 (TEMP_THRESHOLD_C = 60°C)：**
- 风扇在温度 >60°C 时强制启动
- 最小风扇转速 50%（TEMP_THRESHOLD 保护）
- PID 控制器根据温度误差调节风扇转速

**PTC 输出限制：**
- PID 输出范围：0-100%
- 软启动：3秒内从 0% 线性增加到目标 PWM
- 控制目标温度范围：30-50°C

---

## 2. 需要删除的文件

### 2.1 完全删除

| 文件 | 路径 | 说明 |
|------|------|------|
| SafetyGuard.h | `src/SafetyGuard.h` | SafetyGuard 类定义 |
| SafetyGuard.cpp | `src/SafetyGuard.cpp` | SafetyGuard 类实现 |

---

## 3. 需要修改的文件

### 3.1 config.h

**删除的安全相关常量：**

```cpp
// ============================================================================
// SAFETY THRESHOLDS (DELETE)
// ============================================================================

// DELETE
#define TEMP_CRITICAL_C        75.0f
#define TEMP_CRITICAL_MARGIN_C  0.1f

// DELETE
#define SENSOR_FAILURE_THRESHOLD      5
#define SENSOR_RECOVERY_INTERVAL_MS   10000  // 10 seconds
#define TEMP_RISE_TEST_DURATION_MS    180000  // 3 minutes
#define TEMP_RISE_MIN_C               1.0f
#define SENSOR_OUT_OF_RANGE_THRESHOLD 2
#define STABLE_READS_THRESHOLD        10

// ============================================================================
// SAFETY EVENTS (DELETE)
// ============================================================================

// DELETE
enum SafetyEvent {
    SAFETY_NONE = 0,
    SAFETY_OVERTEMP,
    SAFETY_SENSOR_FAILURE,
    SAFETY_TEMP_RISE_FAILURE,
    SAFETY_OUT_OF_RANGE
};
```

**保留的常量（用于风扇控制）：**
- `TEMP_THRESHOLD_C` - 60°C（风扇启动阈值）
- `TEMP_VALID_MIN_C` - -10°C（传感器有效范围）
- `TEMP_VALID_MAX_C` - 85°C（传感器有效范围）
- `TEMP_VALID_HUMIDITY_MIN_PCT` - 0%（传感器有效范围）
- `TEMP_VALID_HUMIDITY_MAX_PCT` - 100%（传感器有效范围）

**说明：** `TEMP_VALID_*` 常量用于传感器读数有效性验证，应保留在 `SHT30Driver` 内部。

---

### 3.2 main.cpp

**删除的代码：**

```cpp
// DELETE
#include "SafetyGuard.h"

// DELETE - in setup()
// Initialize safety guard
log("Initializing safety guard...");
SafetyGuard::init();

// DELETE - in taskControl()
// 3. Check safety (updated signature - v2.1)
SafetyGuard::check(temp, humidity, sensorOK);
SafetyEvent lastEvent = SafetyGuard::getLastEvent();
bool safetyLocked = SafetyGuard::isLocked();

if (safetyLocked) {
    ControlSystem::enablePTC(false);
    PWMDriver::setPTCPWM(0);
    log("Safety lock active: %s", SafetyGuard::getEventName(lastEvent));
}

// 4. Update safety state atomically (DELETE)
ControlSystem::updateSafetyState(lastEvent, safetyLocked);
```

**修改后的 taskControl()：**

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

        // 3. Handle input
        InputEvent inputEvent = InputHandler::getEvent();
        if (inputEvent != INPUT_NONE) {
            processInputEvent(inputEvent);
            InputHandler::clearEvent();
        }

        // 4. Run control cycle (internal state, no parameters - v2.1)
        ControlSystem::runControlCycle();

        // 5. Feed watchdog
        esp_task_wdt_reset();

        // 6. Wait for next period
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(TASK_PERIOD_CONTROL_MS));
    }
}
```

---

### 3.3 ControlSystem.h

**删除的代码：**

```cpp
// DELETE - include
#include "SafetyGuard.h"

// DELETE - in SystemState struct
// Safety state
SafetyEvent lastSafetyEvent;  // Last safety event
bool safetyLocked;       // Safety lock active flag

// DELETE - methods
/**
 * Update safety state (atomic operation)
 * @param event Last safety event
 * @param locked Safety lock status
 */
static void updateSafetyState(SafetyEvent event, bool locked);
```

**修改后的 SystemState：**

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

### 3.4 ControlSystem.cpp

**删除的代码：**

```cpp
// DELETE - method implementation
void ControlSystem::updateSafetyState(SafetyEvent event, bool locked) {
    portENTER_CRITICAL(&stateMutex);
    state.lastSafetyEvent = event;
    state.safetyLocked = locked;
    portEXIT_CRITICAL(&stateMutex);
}
```

**修改说明：**
- 删除 `updateSafetyState()` 方法实现
- 不需要其他修改（SystemState 已在头文件中更新）

---

### 3.5 DisplayManager.cpp

**检查结果：** `DisplayManager.cpp` 不直接使用 `SafetyGuard`，通过 `SystemState` 间接读取状态。

**修改内容：** 无需修改（`SystemState` 已移除安全字段）

---

### 3.6 NetworkManager.cpp

**删除的代码：**

```cpp
// DELETE - include
#include "SafetyGuard.h"

// DELETE - in buildAttributesJSON()
doc["safety_locked"] = SafetyGuard::isLocked();
doc["last_safety_event"] = SafetyGuard::getEventName(SafetyGuard::getLastEvent());
```

**修改后的 buildAttributesJSON()：**

```cpp
bool NetworkManager::buildAttributesJSON(char* buffer, size_t size) {
    StaticJsonDocument<JSON_BUFFER_SIZE_ATTRIBUTES> doc;

    doc["device_id"] = deviceID;
    doc["uptime_seconds"] = millis() / MS_TO_SEC;
    doc["soft_start_active"] = ControlSystem::isSoftStartActive();
    // REMOVED: safety_locked, last_safety_event

    size_t bytesWritten = serializeJson(doc, buffer, size);

    if (bytesWritten == size) {
        log("WARNING: JSON buffer exactly full, possible truncation (attributes JSON)");
    }
    if (bytesWritten > size) {
        log("ERROR: JSON buffer too small, data truncated (attributes JSON)");
    }

    return (bytesWritten > 0 && bytesWritten < size);
}
```

---

## 4. 安全检查保留（可选）

### 4.1 推荐做法

**测试阶段（当前）：**
- 删除 SafetyGuard，保持代码简洁
- 依赖风扇阈值和 PID 保护
- 收集运行数据，监控温度曲线

**生产阶段（可选）：**
- 根据测试数据添加必要的安全机制
- 可以在 `ControlSystem` 内部实现简单的超温检查
- 例如：如果 `currentTemp > 65°C`，强制关闭 PTC

### 4.2 简化超温检查示例

**如果需要，可以在 ControlSystem 中添加：**

```cpp
// In ControlSystem::runControlCycle()
// Simple overtemp protection (optional)
if (state.currentTemp > 65.0f) {  // 5°C margin above threshold
    state.ptcPWM = 0;
    log("Overtemp protection: temp %.1f°C > 65°C", state.currentTemp);
}
```

---

## 5. 执行清单

### 5.1 删除文件

- [ ] 删除 `src/SafetyGuard.h`
- [ ] 删除 `src/SafetyGuard.cpp`

### 5.2 修改文件

- [ ] 修改 `src/config.h`
  - [ ] 删除 `TEMP_CRITICAL_C`
  - [ ] 删除 `TEMP_CRITICAL_MARGIN_C`
  - [ ] 删除 `SENSOR_FAILURE_THRESHOLD`
  - [ ] 删除 `SENSOR_RECOVERY_INTERVAL_MS`
  - [ ] 删除 `TEMP_RISE_TEST_DURATION_MS`
  - [ ] 删除 `TEMP_RISE_MIN_C`
  - [ ] 删除 `SENSOR_OUT_OF_RANGE_THRESHOLD`
  - [ ] 删除 `STABLE_READS_THRESHOLD`
  - [ ] 删除 `enum SafetyEvent`

- [ ] 修改 `src/main.cpp`
  - [ ] 删除 `#include "SafetyGuard.h"`
  - [ ] 删除 `SafetyGuard::init()` 调用
  - [ ] 删除 `taskControl()` 中的 SafetyGuard 检查代码
  - [ ] 删除 `ControlSystem::updateSafetyState()` 调用

- [ ] 修改 `src/ControlSystem.h`
  - [ ] 删除 `#include "SafetyGuard.h"`
  - [ ] 从 `SystemState` 删除 `lastSafetyEvent` 字段
  - [ ] 从 `SystemState` 删除 `safetyLocked` 字段
  - [ ] 删除 `updateSafetyState()` 方法声明

- [ ] 修改 `src/ControlSystem.cpp`
  - [ ] 删除 `updateSafetyState()` 方法实现

- [ ] 修改 `src/NetworkManager.cpp`
  - [ ] 删除 `#include "SafetyGuard.h"`
  - [ ] 从 `buildAttributesJSON()` 删除 `safety_locked` 字段
  - [ ] 从 `buildAttributesJSON()` 删除 `last_safety_event` 字段

- [ ] 修改 `src/DisplayManager.cpp`
  - [ ] 无需修改（通过 SystemState 间接读取）

### 5.3 验证

- [ ] 编译成功（零警告）
- [ ] 运行测试
- [ ] 验证风扇阈值控制正常
- [ ] 验证 PID 温控正常
- [ ] 验证系统在正常温度范围内运行

---

## 6. 回滚计划

**如果出现问题，可以恢复 SafetyGuard：**

1. 从版本控制系统恢复 `SafetyGuard.h` 和 `SafetyGuard.cpp`
2. 恢复 `config.h` 中的安全常量
3. 恢复 `main.cpp` 中的 SafetyGuard 调用
4. 恢复 `ControlSystem.h/.cpp` 中的安全状态字段
5. 恢复 `NetworkManager.cpp` 中的安全事件发布

---

**文档版本:** v3.0
**最后更新:** 2026-03-16
**状态:** 待 Linus Reviewer 审核
