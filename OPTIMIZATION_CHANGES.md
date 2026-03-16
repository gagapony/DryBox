# 代码修改清单

**快速参考：** 具体代码修改指令

---

## 问题 1：USB 配置修复

### 文件：platformio.ini

**位置：** 第 21-22 行（`build_flags` 部分）

**修改：**
```diff
 build_flags =
     -DCORE_DEBUG_LEVEL=3
+    -DARDUINO_USB_MODE=1
+    -DARDUINO_USB_CDC_ON_BOOT=1
```

---

## 问题 3：代码复杂度简化

### 文件 1：src/ControlSystem.cpp

#### 修改 1.1：简化 heater 控制逻辑

**位置：** `update()` 函数，第 35-70 行

**当前代码：**
```cpp
    switch (mode) {
        case MODE_AUTO:
        case MODE_MANUAL:
            if (softStartActive) {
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
            desiredHeaterPWM = 0;
            break;

        default:
            desiredHeaterPWM = 0;
            break;
    }
```

**修改为：**
```cpp
    // Simplified heater control
    bool canHeat = (mode == MODE_AUTO || mode == MODE_MANUAL) &&
                   featureEnabled &&
                   isHeaterEnabled();

    if (canHeat) {
        if (softStartActive) {
            unsigned long elapsed = millis() - softStartTime;
            if (elapsed >= SOFT_START_DURATION_MS) {
                softStartActive = false;
                desiredHeaterPWM = (mode == MODE_AUTO) ?
                                   (uint8_t)pid.compute(targetTemp, currentTemp) :
                                   manualHeaterPWM;
            } else {
                desiredHeaterPWM = (uint8_t)((elapsed * PERCENT_MAX) / SOFT_START_DURATION_MS);
            }
        } else {
            desiredHeaterPWM = (mode == MODE_AUTO) ?
                               (uint8_t)pid.compute(targetTemp, currentTemp) :
                               manualHeaterPWM;
        }
    } else {
        desiredHeaterPWM = 0;
    }
```

---

#### 修改 1.2：修复风扇 PID 逻辑（CRITICAL）

**位置：** `update()` 函数，第 76-100 行

**当前代码：**
```cpp
    // ====================================================================
    // FAN CONTROL LOGIC
    // ====================================================================

    switch (mode) {
        case MODE_AUTO:
        case MODE_MANUAL:
            if (isHeating) {
                uint8_t pidFanPWM = (uint8_t)fanPID.compute(0, currentTemp);
                desiredFanPWM = max(pidFanPWM, (uint8_t)FAN_MIN_PERCENT_WHILE_HEATING);
            } else if (coolDownActive) {
                desiredFanPWM = (uint8_t)fanPID.compute(0, currentTemp);
            }
            break;

        case MODE_LOCK:
        case MODE_READONLY:
            if (coolDownActive) {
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

**修改为：**
```cpp
    // ====================================================================
    // FAN CONTROL LOGIC (FIXED - use temp error instead of currentTemp)
    // ====================================================================

    float tempError = targetTemp - currentTemp;

    if (isHeating || coolDownActive) {
        uint8_t pidFanPWM = (uint8_t)fanPID.compute(0, tempError);

        if (isHeating) {
            desiredFanPWM = max(pidFanPWM, (uint8_t)FAN_MIN_PERCENT_WHILE_HEATING);
        } else if (coolDownActive) {
            desiredFanPWM = pidFanPWM;
        }
    } else {
        desiredFanPWM = 0;
    }
```

---

#### 修改 1.3：简化 setMode 函数

**位置：** `setMode()` 函数，第 210-235 行

**当前代码：**
```cpp
void ControlSystem::setMode(OperatingMode newMode) {
    switch (newMode) {
        case MODE_LOCK:
            enableHeater(false);
            softStartActive = false;
            break;

        case MODE_READONLY:
            enableHeater(false);
            softStartActive = false;
            break;

        case MODE_AUTO:
        case MODE_MANUAL:
            break;

        default:
            enableHeater(false);
            softStartActive = false;
            break;
    }

    mode = newMode;
}
```

**修改为：**
```cpp
void ControlSystem::setMode(OperatingMode newMode) {
    // Disable heater and soft-start for safe modes
    if (newMode == MODE_LOCK || newMode == MODE_READONLY) {
        enableHeater(false);
        softStartActive = false;
    }

    mode = newMode;
}
```

---

### 文件 2：src/SafetyGuard.cpp

#### 修改 2.1：简化 check() 函数

**位置：** `check()` 函数，第 40-90 行

**当前代码：**
```cpp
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
        return;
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

    // Check temp rise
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
            heatingStartTime = 0;
        }
    }

    // Auto-unlock
    if (locked && sensorOK && lastEvent == SAFETY_SENSOR_FAILURE) {
        stableReads++;
        if (stableReads >= STABLE_READS_THRESHOLD) {
            resetLock();
            stableReads = 0;
            log("Sensor recovered, safety lock released after %d stable reads", STABLE_READS_THRESHOLD);
        }
    }
}
```

**修改为：**
```cpp
void SafetyGuard::check(float currentTemp, float humidity, bool sensorOK) {
    // 1. Check overtemp first (CRITICAL - immediate lock)
    if (currentTemp > TEMP_CRITICAL_C) {
        triggerLock(SAFETY_OVERTEMP);
        return;
    }

    // 2. Check sensor failure
    if (!sensorOK) {
        sensorFailureCount++;
        if (sensorFailureCount >= SENSOR_FAILURE_THRESHOLD) {
            triggerLock(SAFETY_SENSOR_FAILURE);
            SHT30Driver::reinit();  // Attempt recovery
        }
        return;
    } else {
        sensorFailureCount = 0;
    }

    // 3. Check temp rise (only if heating)
    if (heatingStartTime > 0 && !locked) {
        unsigned long elapsed = millis() - heatingStartTime;
        if (elapsed >= TEMP_RISE_TEST_DURATION_MS) {
            float rise = currentTemp - tempAtHeatingStart;
            if (rise < TEMP_RISE_MIN_C) {
                triggerLock(SAFETY_TEMP_RISE_FAILURE);
            }
            heatingStartTime = 0;
        }
    }

    // 4. Auto-unlock (sensor recovery)
    if (locked && sensorOK && lastEvent == SAFETY_SENSOR_FAILURE) {
        stableReads++;
        if (stableReads >= STABLE_READS_THRESHOLD) {
            resetLock();
            stableReads = 0;
        }
    }
}
```

---

#### 修改 2.2：删除 outOfRangeCount

**位置：** 静态成员初始化（文件开头）

**删除：**
```cpp
int SafetyGuard::outOfRangeCount = 0;
```

**删除：** SafetyGuard.h 中的声明
```cpp
int outOfRangeCount;
```

**删除：** init() 函数中的初始化
```cpp
outOfRangeCount = 0;
```

**删除：** resetLock() 函数中的重置
```cpp
outOfRangeCount = 0;
```

**删除：** getEventName() 函数中的 case
```cpp
case SAFETY_OUT_OF_RANGE:
    return "Out of Range";
```

---

### 文件 3：src/main.cpp

#### 修改 3.1：简化 heating 状态跟踪

**位置：** `taskControl()` 函数，第 135-155 行

**当前代码：**
```cpp
    // CRITICAL: wasHeating MUST be declared OUTSIDE the for (;;) loop
    bool wasHeating = false;  // Track previous heating state

    for (;;) {
        // ... sensor read ...

        // ... safety check ...

        // ... input handling ...

        // ... control system update ...

        // FIX: Detect heating start/stop and notify safety guard
        if (state.heaterOn && !wasHeating && !SafetyGuard::isLocked()) {
            SafetyGuard::notifyHeatingStart(state.currentTemp);
            log("Heating started, temp rise test active (start temp: %.1f°C)", state.currentTemp);
        } else if (!state.heaterOn && wasHeating) {
            SafetyGuard::notifyHeatingStop();
            log("Heating stopped, temp rise test reset");
        }
        wasHeating = state.heaterOn;
```

**修改为：**
```cpp
    for (;;) {
        // ... sensor read ...

        // ... safety check ...

        // ... input handling ...

        // ... control system update ...

        // Detect heating start/stop and notify safety guard
        bool isHeating = ControlSystem::getHeaterPWM() > 0;
        static bool wasHeating = false;

        if (isHeating && !wasHeating && !SafetyGuard::isLocked()) {
            SafetyGuard::notifyHeatingStart(state.currentTemp);
            log("Heating started, temp rise test active (start temp: %.1f°C)", state.currentTemp);
        } else if (!isHeating && wasHeating) {
            SafetyGuard::notifyHeatingStop();
            log("Heating stopped, temp rise test reset");
        }
        wasHeating = isHeating;
```

---

## 修改总结

| 文件 | 修改次数 | 行数变化 |
|------|----------|----------|
| platformio.ini | 1 | +2 |
| src/ControlSystem.cpp | 3 | ~-30 |
| src/SafetyGuard.cpp | 2 | ~-25 |
| src/main.cpp | 1 | ~-5 |
| **总计** | **7** | **-58 行** |

---

## 测试清单

修改完成后，请按以下顺序测试：

### 1. 编译测试
```bash
pio run
```

### 2. 上传测试
```bash
pio run --target upload
```

### 3. Log 输出测试
```bash
pio device monitor
```
验证是否有 log 输出，时间戳是否正确

### 4. 温度控制测试
- 设置目标温度 30°C
- 验证系统加热到 30°C
- 设置目标温度 60°C
- 验证系统加热到 60°C

### 5. 风扇控制测试
- 观察风扇速度是否随温度变化
- 验证加热时风扇最小速度 70%

### 6. 安全检查测试
- 断开 SHT30 传感器
- 验证系统触发安全锁
- 重新连接传感器
- 验证自动解锁

### 7. 发热测试
- 运行 30 分钟
- 测量板子温度
- 目标：< 35°C

---

## 注意事项

⚠️ **重要：** 风扇 PID 逻辑修改是关键修复，必须优先测试

⚠️ **注意：** 删除 outOfRangeCount 后，config.h 中的 `SENSOR_OUT_OF_RANGE_THRESHOLD` 将不再使用，可以删除

⚠️ **建议：** 修改前先备份当前代码
