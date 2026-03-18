# 智能烘干箱代码修复计划

**日期:** 2026-03-13
**审查者:** Linus Reviewer
**文档版本:** v2.0
**最后更新:** 修复 Linus Reviewer 指出的所有关键问题

---

## 目录

1. [问题概览](#问题概览)
2. [修复方案详情](#修复方案详情)
3. [测试计划](#测试计划)
4. [风险评估](#风险评估)

---

## 问题概览

| # | 问题 | 文件 | 严重程度 |
|---|------|------|---------|
| 1 | 看门狗初始化错误 | main.cpp | 高 |
| 2 | 温度上升检测失效与冷却误触发 | SafetyGuard.cpp | 高 |
| 3 | JSON 缓冲区溢出风险 | NetworkManager.cpp | 中 |
| 4 | 传感器恢复解锁过早 | SafetyGuard.cpp | 中 |

## v2.0 关键变更（针对 Linus Reviewer 反馈）

1. **添加 `notifyHeatingStop()` 函数** - 防止冷却期间误触发 SAFETY_TEMP_RISE_FAILURE
   - 加热器停止时必须调用此函数
   - 重置 `heatingStartTime` 和 `tempAtHeatingStart`
   - 防止温度下降时负 rise 值导致误锁定

2. **删除"可选增强"温度稳定性检查** - 该功能有严重 bug
   - tempHistory 数组初始化问题
   - 方差检查可能导致永久锁定
   - 不符合 KISS 原则

3. **为 `wasHeating` 添加 CRITICAL 注释** - 必须在 for (;;) 循环外声明
   - 解释为什么必须在循环外声明
   - 防止未来的误修改

4. **改进 JSON 序列化检查** - 当 bytesWritten == size 时记录警告
   - 可能表示缓冲区刚好填满或被截断
   - 提早发现潜在的缓冲区问题

5. **补充边界条件测试** - 增加关键边界测试用例
   - 温度刚好上升 1.0°C（边界值）
   - JSON 缓冲区刚好填满
   - 加热器在温度上升测试期间停止

---

## 修复方案详情

### 问题 1: 看门狗初始化错误

#### 根本原因

在 `main.cpp` 的三个 FreeRTOS 任务（`taskControl`、`taskNetwork`、`taskDisplay`）中都调用了 `esp_task_wdt_init(WATCHDOG_TIMEOUT_SEC, true)`。根据 ESP-IDF 文档，`esp_task_wdt_init()` 应该在系统启动时只调用一次。重复调用可能导致：

- 看门狗行为异常
- 系统不可预期的重启
- 资源浪费和潜在的竞态条件

#### 影响分析

- **严重程度:** 高 - 可能导致系统不稳定和不可预期的重启
- **触发条件:** 所有任务启动时都会触发
- **潜在后果:** 系统运行期间可能出现随机重启

#### 修复方案

**文件:** `src/main.cpp`

**变更 1.1: 在 `setup()` 中初始化看门狗**

```cpp
/**
 * @brief Setup function
 */
void setup() {
    // Initialize serial for logging
    Serial.begin(SERIAL_BAUD_RATE);
    delay(DELAY_100_MS);

    log("========================================");
    log("Smart Drying Module Booting...");
    log("========================================");

    // Initialize system watchdog (ONE TIME ONLY)
    log("Initializing system watchdog...");
    esp_task_wdt_init(WATCHDOG_TIMEOUT_SEC, true);

    // Configure time for logging
    configTime(0, 0, "pool.ntp.org");
    delay(DELAY_1000_MS);

    // ... (rest of setup remains unchanged)
}
```

**变更 1.2: 从任务中移除 `esp_task_wdt_init()`**

在 `taskControl()` 中：

```cpp
void taskControl(void* pvParameters) {
    // Initialize watchdog for this task
    esp_task_wdt_add(NULL);  // REMOVED: esp_task_wdt_init()

    TickType_t lastWakeTime = xTaskGetTickCount();

    log("Task Control started");

    for (;;) {
        // ... (rest of task remains unchanged)

        // Feed watchdog
        esp_task_wdt_reset();

        // Wait for next period
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(TASK_PERIOD_CONTROL_MS));
    }
}
```

在 `taskNetwork()` 中：

```cpp
void taskNetwork(void* pvParameters) {
    // Initialize watchdog for this task
    esp_task_wdt_add(NULL);  // REMOVED: esp_task_wdt_init()

    log("Task Network started");

    for (;;) {
        // ... (rest of task remains unchanged)

        // Feed watchdog
        esp_task_wdt_reset();

        // Small delay to prevent CPU hogging
        vTaskDelay(pdMS_TO_TICKS(DELAY_100_MS));
    }
}
```

在 `taskDisplay()` 中：

```cpp
void taskDisplay(void* pvParameters) {
    // Initialize watchdog for this task
    esp_task_wdt_add(NULL);  // REMOVED: esp_task_wdt_init()

    TickType_t lastWakeTime = xTaskGetTickCount();

    log("Task Display started");

    for (;;) {
        // ... (rest of task remains unchanged)

        // Feed watchdog
        esp_task_wdt_reset();

        // Wait for next period
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(TASK_PERIOD_DISPLAY_MS));
    }
}
```

#### 验证步骤

1. 编译代码确认没有语法错误
2. 启动系统，查看串口日志确认看门狗只初始化一次
3. 运行至少 24 小时，观察是否有异常重启
4. 使用 FreeRTOS 任务监控工具确认所有任务正常运行

---

### 问题 2: 温度上升检测失效与冷却误触发

#### 根本原因

1. **原问题：** `notifyHeatingStart()` 只设置了 `heatingStartTime = millis();`，但从未设置 `tempAtHeatingStart`
2. **原问题：** `notifyHeatingStart()` 函数在整个项目中从未被调用
3. **原问题：** 注释声称"This is set in check() when heater is active"，但 `check()` 函数中也没有设置 `tempAtHeatingStart`
4. **CRITICAL：** `heatingStartTime` 在加热器停止后不会被重置
   - 结果：正常冷却时，温度下降会导致 rise 变成负数，触发 SAFETY_TEMP_RISE_FAILURE
   - 这是严重的误触发 bug

这导致温度上升安全检测完全失效或误触发：
- 如果加热器启动但温度没有上升（例如，加热器故障），系统不会检测到
- `tempAtHeatingStart` 始终为 0.0f
- **正常冷却时会误触发锁定**（温度下降 → rise 为负 → < 1.0°C → 锁定）

#### 影响分析

- **严重程度:** 高 - 关键安全功能失效 + 误触发锁定
- **触发条件:** 加热器启动但温度未能正常上升，或正常冷却期间
- **潜在后果:** 设备过热或加热器故障时系统不会自动锁定，或正常冷却时误触发锁定

#### 修复方案

**文件:** `src/SafetyGuard.h` 和 `src/SafetyGuard.cpp`

**变更 2.1: 修改 `notifyHeatingStart()` 接受温度参数**

在 `src/SafetyGuard.h` 中：

```cpp
    /**
     * Notify that heating has started (for temp rise test)
     * @param currentTemp Current temperature when heating starts
     */
    static void notifyHeatingStart(float currentTemp);

    /**
     * Notify that heating has stopped (reset temp rise test)
     * CRITICAL: Must be called when heater stops to avoid false lock during cooling
     */
    static void notifyHeatingStop();
```

在 `src/SafetyGuard.cpp` 中：

```cpp
/**
 * @brief Notify that heating has started (for temp rise test)
 */
void SafetyGuard::notifyHeatingStart(float currentTemp) {
    heatingStartTime = millis();
    tempAtHeatingStart = currentTemp;  // FIX: Capture initial temperature
}

/**
 * @brief Notify that heating has stopped (reset temp rise test)
 * CRITICAL: Must be called when heater stops to avoid false lock during cooling
 */
void SafetyGuard::notifyHeatingStop() {
    heatingStartTime = 0;  // CRITICAL: Reset to prevent false lock during cooling
    tempAtHeatingStart = 0.0f;
}
```

**变更 2.2: 在 taskControl() 中正确调用 notifyHeatingStart/Stop**

**文件:** `src/main.cpp`

在 `taskControl()` 中添加逻辑：

```cpp
void taskControl(void* pvParameters) {
    // Initialize watchdog for this task
    esp_task_wdt_add(NULL);

    TickType_t lastWakeTime = xTaskGetTickCount();

    log("Task Control started");

    // CRITICAL: wasHeating MUST be declared OUTSIDE the for (;;) loop
    // If declared inside, it will be re-initialized every iteration, breaking the heating state detection
    bool wasHeating = false;  // Track previous heating state

    for (;;) {
        // Read sensor
        bool sensorOK = SHT30Driver::readTemperatureHumidity(state.currentTemp, state.humidity);

        // Check safety
        SafetyGuard::check(state.currentTemp, state.humidity, sensorOK);
        state.safetyEvent = SafetyGuard::getLastEvent();

        if (SafetyGuard::isLocked()) {
            ControlSystem::enableHeater(false);
            PWMDriver::setHeaterPWM(0);
            log("Safety lock active: %s", SafetyGuard::getEventName(state.safetyEvent));
        }

        // Handle input
        state.inputEvent = InputHandler::getEvent();
        if (state.inputEvent != INPUT_NONE) {
            processInputEvent(state.inputEvent);
            InputHandler::clearEvent();
        }

        // Control system update
        ControlSystem::update(state.currentTemp, state.targetTemp);
        state.heaterPWM = ControlSystem::getHeaterPWM();
        state.fanPWM = ControlSystem::getFanPWM();
        state.heaterOn = (state.heaterPWM > 0);

        // FIX: Detect heating start/stop and notify safety guard
        if (state.heaterOn && !wasHeating && !SafetyGuard::isLocked()) {
            SafetyGuard::notifyHeatingStart(state.currentTemp);
            log("Heating started, temp rise test active (start temp: %.1f°C)", state.currentTemp);
        } else if (!state.heaterOn && wasHeating) {
            // CRITICAL: Notify heating stop to prevent false lock during cooling
            SafetyGuard::notifyHeatingStop();
            log("Heating stopped, temp rise test reset");
        }
        wasHeating = state.heaterOn;

        // Feed watchdog
        esp_task_wdt_reset();

        // Wait for next period
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(TASK_PERIOD_CONTROL_MS));
    }
}
```

**变更 2.3: 改进 `check()` 中的温度上升检测逻辑**

**文件:** `src/SafetyGuard.cpp`

```cpp
/**
 * @brief Perform all safety checks
 */
void SafetyGuard::check(float currentTemp, float humidity, bool sensorOK) {
    // Check out of range first
    bool outOfRange = (currentTemp < TEMP_VALID_MIN_C ||
                       currentTemp > TEMP_VALID_MAX_C ||
                       humidity < TEMP_VALID_HUMIDITY_MIN_PCT ||
                       humidity > TEMP_VALID_HUMIDITY_MAX_PCT);

    if (outOfRange) {
        outOfRangeCount++;
        if (outOfRangeCount >= SENSOR_OUT_OF_RANGE_THRESHOLD) {
            triggerLock(SAFETY_OUT_OF_RANGE);
        }
        return;  // Skip other checks if out of range
    } else {
        outOfRangeCount = 0;
    }

    // Check sensor failure
    if (!sensorOK) {
        sensorFailureCount++;
        if (sensorFailureCount >= SENSOR_FAILURE_THRESHOLD) {
            triggerLock(SAFETY_SENSOR_FAILURE);
        }

        // Recovery attempt logic
        unsigned long now = millis();
        if (now - lastRecoveryAttempt >= SENSOR_RECOVERY_INTERVAL_MS) {
            lastRecoveryAttempt = now;
            // Attempt recovery - reinitialize sensor
            SHT30Driver::reinit();
        }
        return;
    } else {
        sensorFailureCount = 0;
    }

    // Check overtemp
    if (currentTemp > TEMP_CRITICAL_C) {
        triggerLock(SAFETY_OVERTEMP);
        return;
    }

    // FIX: Check temp rise (only if heating and not locked)
    // Note: heatingStartTime is reset by notifyHeatingStop() to prevent false locks during cooling
    if (heatingStartTime > 0 && !locked) {
        unsigned long elapsed = millis() - heatingStartTime;
        if (elapsed >= TEMP_RISE_TEST_DURATION_MS) {
            float rise = currentTemp - tempAtHeatingStart;
            if (rise < TEMP_RISE_MIN_C) {
                triggerLock(SAFETY_TEMP_RISE_FAILURE);
                log("Temp rise test failed: only %.1f°C rise in %d min",
                    rise, TEMP_RISE_TEST_DURATION_MS / 60000);
            } else {
                log("Temp rise test passed: %.1f°C rise in %d min",
                    rise, TEMP_RISE_TEST_DURATION_MS / 60000);
            }
            heatingStartTime = 0;  // Test complete
        }
    }

    // Auto-unlock if sensor recovers (for sensor failure only)
    if (locked && sensorOK && lastEvent == SAFETY_SENSOR_FAILURE) {
        stableReads++;
        if (stableReads >= STABLE_READS_THRESHOLD) {  // 3 consecutive good reads
            resetLock();
            stableReads = 0;
        }
    }
}
```

#### 验证步骤

1. 编译代码确认没有语法错误
2. 测试加热器启动：确认 `notifyHeatingStart()` 被正确调用，且 `tempAtHeatingStart` 被正确设置
3. 测试温度上升检测：
   - 正常加热：3 分钟后温度应该上升至少 1.0°C，系统不应锁定
   - 模拟加热器故障（断开加热器）：3 分钟后温度应该锁定
4. 检查日志确认温度上升测试的状态

---

### 问题 3: JSON 缓冲区溢出风险

#### 根本原因

在 `NetworkManager.cpp` 的 `buildStateJSON()`、`buildAttributesJSON()` 和 `buildDiscoveryJSON()` 函数中，使用 `serializeJson(doc, buffer, size)` 时没有检查返回值。根据 ArduinoJson 文档，`serializeJson()` 返回写入的字节数。如果缓冲区太小，数据会被静默截断，导致：

- MQTT 发布不完整的数据
- Home Assistant 可能无法正确解析
- 远程监控和控制失败

#### 影响分析

- **严重程度:** 中 - 影响远程监控功能
- **触发条件:** JSON 数据超出缓冲区大小
- **潜在后果:** 静默数据丢失，远程端收到不完整的数据

#### 修复方案

**文件:** `src/NetworkManager.h` 和 `src/NetworkManager.cpp`

**变更 3.1: 修改 JSON 构建函数返回序列化结果**

在 `src/NetworkManager.h` 中：

```cpp
    // JSON Building
    static bool buildStateJSON(char* buffer, size_t size, float temp,
                              float humidity, float targetTemp, uint8_t heatPWM,
                              uint8_t fanPWM, bool heaterOn, const char* mode);
    static bool buildAttributesJSON(char* buffer, size_t size);
    static bool buildDiscoveryJSON(char* buffer, size_t size);
```

在 `src/NetworkManager.cpp` 中修改三个函数：

```cpp
/**
 * @brief Build state JSON payload
 * @return true if serialization successful, false if truncated
 */
bool NetworkManager::buildStateJSON(char* buffer, size_t size, float temp,
                                   float humidity, float targetTemp, uint8_t heatPWM,
                                   float fanPWM, bool heaterOn, const char* mode) {
    StaticJsonDocument<JSON_BUFFER_SIZE_STATE> doc;

    doc["temperature"] = round(temp * JSON_FLOAT_SCALE) / JSON_FLOAT_DIVISOR;
    doc["humidity"] = round(humidity * JSON_FLOAT_SCALE) / JSON_FLOAT_DIVISOR;
    doc["target_temperature"] = round(targetTemp * JSON_FLOAT_SCALE) / JSON_FLOAT_DIVISOR;
    doc["heater_power"] = heatPWM;
    doc["fan_power"] = fanPWM;
    doc["heater_state"] = heaterOn ? "ON" : "OFF";
    doc["mode"] = mode;

    size_t bytesWritten = serializeJson(doc, buffer, size);

    // FIX: Check for truncation and warning condition
    // bytesWritten == size means buffer is exactly full or truncated
    if (bytesWritten == size) {
        log("WARNING: JSON buffer exactly full, possible truncation (state JSON)");
    }
    if (bytesWritten > size) {
        log("ERROR: JSON buffer too small, data truncated (state JSON)");
    }

    return (bytesWritten > 0 && bytesWritten < size);
}

/**
 * @brief Build attributes JSON payload
 * @return true if serialization successful, false if truncated
 */
bool NetworkManager::buildAttributesJSON(char* buffer, size_t size) {
    StaticJsonDocument<JSON_BUFFER_SIZE_ATTRIBUTES> doc;

    doc["device_id"] = deviceID;
    doc["uptime_seconds"] = millis() / MS_TO_SEC;
    doc["safety_locked"] = SafetyGuard::isLocked();
    doc["last_safety_event"] = SafetyGuard::getEventName(SafetyGuard::getLastEvent());
    doc["soft_start_active"] = ControlSystem::isSoftStartActive();
    doc["cooldown_active"] = ControlSystem::isCooldownActive();

    size_t bytesWritten = serializeJson(doc, buffer, size);

    // FIX: Check for truncation and warning condition
    if (bytesWritten == size) {
        log("WARNING: JSON buffer exactly full, possible truncation (attributes JSON)");
    }
    if (bytesWritten > size) {
        log("ERROR: JSON buffer too small, data truncated (attributes JSON)");
    }

    return (bytesWritten > 0 && bytesWritten < size);
}

/**
 * @brief Build Home Assistant discovery JSON payload
 * @return true if serialization successful, false if truncated
 */
bool NetworkManager::buildDiscoveryJSON(char* buffer, size_t size) {
    StaticJsonDocument<JSON_BUFFER_SIZE_DISCOVERY> doc;

    // Device info
    JsonObject device = doc.createNestedObject("device");
    device["identifiers"] = deviceID;
    device["name"] = "Smart Drying Module";
    device["model"] = "ESP32-C3";
    device["manufacturer"] = "Custom";

    // Climate entity config
    doc["name"] = "Smart Drying Module";
    doc["unique_id"] = String("smart-drying-climate-") + deviceID;
    doc["min_temp"] = TEMP_MIN_C;
    doc["max_temp"] = TEMP_MAX_C;
    doc["temp_step"] = TEMP_STEP_C;
    doc["modes"] = "auto";

    JsonArray modes = doc.createNestedArray("modes");
    modes.add("auto");
    modes.add("manual");
    modes.add("off");

    doc["power_command_topic"] = getCommandTopic();
    doc["temperature_command_topic"] = getCommandTopic();
    doc["temperature_state_topic"] = getStateTopic();
    doc["current_temperature_topic"] = getStateTopic();
    doc["availability_topic"] = getAvailabilityTopic();
    doc["payload_on"] = "ON";
    doc["payload_off"] = "OFF";

    size_t bytesWritten = serializeJson(doc, buffer, size);

    // FIX: Check for truncation and warning condition
    if (bytesWritten == size) {
        log("WARNING: JSON buffer exactly full, possible truncation (discovery JSON)");
    }
    if (bytesWritten > size) {
        log("ERROR: JSON buffer too small, data truncated (discovery JSON)");
    }

    return (bytesWritten > 0 && bytesWritten < size);
}
```

**变更 3.2: 在发布函数中处理 JSON 构建失败**

```cpp
/**
 * @brief Publish current state to MQTT
 */
bool NetworkManager::publishState(float temp, float humidity, float targetTemp,
                                uint8_t heatPWM, uint8_t fanPWM, bool heaterOn) {
    if (!mqttClient.connected()) {
        return false;
    }

    // Determine mode name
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
        default:
            modeName = "UNKNOWN";
    }

    char buffer[JSON_BUFFER_SIZE_STATE];
    if (!buildStateJSON(buffer, sizeof(buffer), temp, humidity, targetTemp,
                       heatPWM, fanPWM, heaterOn, modeName)) {
        log("ERROR: State JSON serialization failed (buffer too small)");
        return false;  // FIX: Don't publish truncated data
    }

    return mqttClient.publish(getStateTopic().c_str(), buffer, true);
}

/**
 * @brief Publish device attributes to MQTT
 */
bool NetworkManager::publishAttributes() {
    if (!mqttClient.connected()) {
        return false;
    }

    char buffer[JSON_BUFFER_SIZE_ATTRIBUTES];
    if (!buildAttributesJSON(buffer, sizeof(buffer))) {
        log("ERROR: Attributes JSON serialization failed (buffer too small)");
        return false;  // FIX: Don't publish truncated data
    }

    return mqttClient.publish(getAttributesTopic().c_str(), buffer, true);
}

/**
 * @brief Publish Home Assistant discovery config
 */
bool NetworkManager::publishDiscovery() {
    if (!mqttClient.connected()) {
        return false;
    }

    char buffer[JSON_BUFFER_SIZE_DISCOVERY];
    if (!buildDiscoveryJSON(buffer, sizeof(buffer))) {
        log("ERROR: Discovery JSON serialization failed (buffer too small)");
        return false;  // FIX: Don't publish truncated data
    }

    return mqttClient.publish(getDiscoveryTopic().c_str(), buffer, true);
}
```

#### 验证步骤

1. 编译代码确认没有语法错误
2. 测试正常状态发布，确认 MQTT 接收到完整数据
3. 使用 Home Assistant 确认设备正确配置
4. 检查日志确认没有 JSON 序列化错误

---

### 问题 4: 传感器恢复解锁过早

#### 根本原因

在 `SafetyGuard::check()` 中，传感器恢复后的自动解锁逻辑只要求 3 次连续稳定读取（`STABLE_READS_THRESHOLD = 3`）。这意味着只需要 300ms（3 次读取 × 100ms 控制周期）就会解锁。

对于硬件传感器来说，300ms 的时间窗口太短：
- 传感器可能仍然不稳定
- 可能出现瞬态故障后误判为"恢复"
- 可能导致安全锁定过早解除

#### 影响分析

- **严重程度:** 中 - 可能过早解除安全锁定
- **触发条件:** 传感器从故障状态恢复
- **潜在后果:** 传感器实际未稳定时就解除锁定

#### 修复方案

**文件:** `src/config.h` 和 `src/SafetyGuard.cpp`

**变更 4.1: 增加稳定读取阈值**

在 `src/config.h` 中：

```cpp
// ============================================================================
// SAFETY THRESHOLDS
// ============================================================================

#define SENSOR_FAILURE_THRESHOLD      5
#define SENSOR_RECOVERY_INTERVAL_MS   10000  // 10 seconds
#define TEMP_RISE_TEST_DURATION_MS    180000  // 3 minutes
#define TEMP_RISE_MIN_C               1.0f
#define SENSOR_OUT_OF_RANGE_THRESHOLD 2  // Consecutive out-of-range reads
#define STABLE_READS_THRESHOLD        10  // FIX: Increased from 3 to 10 (1 second at 100ms period)
```

**变更 4.2: 改进自动解锁逻辑**

在 `src/SafetyGuard.cpp` 中：

```cpp
    // Auto-unlock if sensor recovers (for sensor failure only)
    if (locked && sensorOK && lastEvent == SAFETY_SENSOR_FAILURE) {
        stableReads++;
        if (stableReads >= STABLE_READS_THRESHOLD) {  // Now 10 consecutive good reads (1 second)
            resetLock();
            stableReads = 0;
            log("Sensor recovered, safety lock released after %d stable reads", STABLE_READS_THRESHOLD);
        }
    }
}
```

**注意：** 不添加温度稳定性检查（tempHistory 数组）。该方案有以下问题：
- tempHistory 数组初始化 bug：在传感器恢复期间数组未正确初始化
- 方差检查可能导致永久锁定：如果温度波动超过 0.5°C，永远不会解锁
- 增加了不必要的复杂度，与 KISS 原则冲突

#### 验证步骤

1. 编译代码确认没有语法错误
2. 模拟传感器故障（断开传感器），确认系统锁定
3. 恢复传感器连接，观察解锁时间（应该需要至少 1 秒）
4. 检查日志确认解锁逻辑正确工作

---

## 测试计划

### 单元测试

1. **看门狗初始化**
   - [ ] 确认 `esp_task_wdt_init()` 只在 `setup()` 中调用一次
   - [ ] 确认所有任务都正确调用 `esp_task_wdt_add(NULL)` 和 `esp_task_wdt_reset()`

2. **温度上升检测**
   - [ ] 测试正常加热：温度应该上升 ≥ 1.0°C，系统不应锁定
   - [ ] 测试加热器故障：温度未上升 ≥ 1.0°C，系统应该锁定
   - [ ] 确认 `notifyHeatingStart()` 被正确调用
   - [ ] 确认 `tempAtHeatingStart` 被正确设置
   - [ ] **边界测试：** 温度刚好上升 1.0°C（边界值），系统不应锁定
   - [ ] **边界测试：** 加热器在温度上升测试期间停止，不应触发锁定
   - [ ] **边界测试：** 加热器停止后开始冷却，不应触发 SAFETY_TEMP_RISE_FAILURE

3. **JSON 序列化**
   - [ ] 测试状态发布：确认 MQTT 接收完整 JSON
   - [ ] 测试属性发布：确认 MQTT 接收完整 JSON
   - [ ] 测试发现发布：确认 Home Assistant 正确配置
   - [ ] 验证缓冲区溢出被正确检测和记录
   - [ ] **边界测试：** JSON 缓冲区刚好填满，应记录警告日志
   - [ ] **边界测试：** JSON 缓冲区溢出，应记录错误日志且不发布数据

4. **传感器恢复解锁**
   - [ ] 模拟传感器故障，确认系统锁定
   - [ ] 恢复传感器，确认解锁时间 ≥ 1 秒
   - [ ] 检查日志确认解锁逻辑正确

### 集成测试

1. **系统稳定性测试**
   - [ ] 运行系统至少 24 小时，观察是否有异常重启
   - [ ] 监控所有任务的 CPU 使用率和内存使用情况

2. **安全功能测试**
   - [ ] 测试过温保护
   - [ ] 测试传感器故障保护
   - [ ] 测试温度上升检测
   - [ ] 测试传感器恢复解锁

3. **网络功能测试**
   - [ ] 测试 WiFi 断开和重连
   - [ ] 测试 MQTT 断开和重连
   - [ ] 测试远程控制命令

### 回归测试

确保修复不会影响现有功能：
- [ ] 正常加热模式
- [ ] 手动模式
- [ ] 锁定模式
- [ ] 只读模式
- [ ] 功能开关
- [ ] 显示更新
- [ ] 按钮控制

---

## 风险评估

### 高风险项

无

### 中风险项

1. **传感器恢复解锁时间增加**
   - **风险:** 从 300ms 增加到 1000ms
   - **缓解:** 这是一个更保守的安全措施，不会引入新风险

2. **JSON 序列化失败导致数据不发布**
   - **风险:** 如果缓冲区太小，状态更新不会发送
   - **缓解:** 当前缓冲区大小（512/256/1024）应该足够；如果遇到问题，可以在日志中检测到

### 低风险项

1. **温度上升检测逻辑变更**
   - **风险:** 新增 `wasHeating` 跟踪逻辑
   - **缓解:** 逻辑简单且经过仔细审查

---

## 修复优先级

| 优先级 | 问题 | 理由 |
|--------|------|------|
| P0 | 问题 1: 看门狗初始化错误 | 可能导致系统不稳定 |
| P0 | 问题 2: 温度上升检测失效 | 关键安全功能失效 |
| P1 | 问题 3: JSON 缓冲区溢出风险 | 影响远程监控功能 |
| P1 | 问题 4: 传感器恢复解锁过早 | 可能过早解除安全锁定 |

---

## 后续建议

1. **增加看门狗日志**
   - 在 `setup()` 中记录看门狗初始化
   - 在每个任务启动时记录看门狗注册

2. **增加 JSON 缓冲区监控**
   - 定期检查 JSON 序列化是否成功
   - 如果频繁失败，考虑增加缓冲区大小

3. **增加温度上升检测日志**
   - 在加热开始时记录初始温度
   - 在测试完成时记录结果

4. **考虑添加硬件看门狗**
   - 除了 FreeRTOS 看门狗，考虑添加外部硬件看门狗
   - 提供双重保护

---

## 签署

**Author:** Architect
**Reviewer:** Linus Reviewer
**Date:** 2026-03-13

## 版本历史

- **v2.0** (2026-03-13): 修复 Linus Reviewer 指出的所有关键问题：
  - 添加 `notifyHeatingStop()` 函数防止冷却期间误触发
  - 删除"可选增强"温度稳定性检查（有严重 bug）
  - 为 `wasHeating` 添加 CRITICAL 注释
  - 改进 JSON 序列化检查，当 `bytesWritten == size` 时记录警告
  - 补充边界条件测试用例

- **v1.0** (2026-03-13): 初始版本（被 Linus Reviewer 拒绝）

---

*此修复计划已针对 Linus Reviewer 的所有反馈进行修复，准备重新提交审查。*
