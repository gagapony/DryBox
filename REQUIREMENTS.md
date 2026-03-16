# REQUIREMENTS.md - Smart Drying Module Specification

**Project:** Smart Drying Module (智能烘干模组)
**MCU:** ESP32-C3
**Date:** 2026-03-16
**Version:** 2.0

---

## 1. Project Overview

### 1.1 Purpose
Develop a smart drying module based on ESP32-C3 that provides precise humidity-based control for drying consumables, with local physical controls and remote integration via Home Assistant and HomeKit.

### 1.2 Scope
- Hardware control: PTC heater, brushless fan, temperature/humidity sensor, OLED display
- Network integration: WiFi connectivity, MQTT with Home Assistant auto-discovery
- Safety mechanisms: Temperature limits, sensor failure detection, over-temperature protection
- User interface: Physical buttons, OLED status display
- Architecture: FreeRTOS-based modular design
- **NEW**: Humidity-based control (replaces temperature-based control)

---

## 2. Hardware Requirements

### 2.1 MCU Specifications
| Parameter | Value |
|-----------|-------|
| MCU | ESP32-C3 |
| Flash | Minimum 4MB |
| RAM | Sufficient for FreeRTOS + tasks |
| Power | 12V DC input (external regulation to 3.3V for MCU) |

### 2.2 Pin Assignments

#### I2C Bus (SDA=GPIO8, SCL=GPIO9)
| Device | Address | Purpose |
|--------|---------|---------|
| SHT30 | 0x44/0x45 | Temperature & humidity sensing |
| OLED (128x64) | 0x3C | Status display (U8g2 driver) |

#### PWM Outputs
| GPIO | Frequency | Device | Function |
|------|-----------|--------|----------|
| GPIO1 | 200 Hz | PTC Heater | Heating control |
| GPIO2 | 500 Hz | 6028 Fan | Fan speed control |

#### Digital Inputs (Buttons)
| GPIO | Function | Trigger Mode |
|------|----------|--------------|
| GPIO3 | UP Button | Active LOW (pull-up) |
| GPIO4 | DOWN Button | Active LOW (pull-up) |
| GPIO5 | MODE Button | Active LOW (pull-up) |

### 2.3 Output Specifications
| Device | Power | Control Range | Resolution |
|--------|-------|---------------|------------|
| PTC Heater | 12V 50W | 0-100% PWM | 1% (8-bit PWM) |
| 6028 Fan | 12V | 0-100% PWM | 1% (8-bit PWM) |

### 2.4 Sensor Specifications
| Parameter | Device | Range | Accuracy | Resolution |
|-----------|--------|-------|----------|------------|
| Temperature | SHT30 | -40°C to 125°C | ±0.2°C | 0.01°C |
| Humidity | SHT30 | 0-100% RH | ±2% RH | 0.01% RH |

---

## 3. Functional Requirements

### 3.1 Control System Architecture (NEW - v2.0)

#### FR-3.1.1: Unified State Management
- **Single Source of Truth**: All system state stored in one unified data structure
- **No Temporary Variables**: All calculations read from and write to state structure
- **Display Direct Access**: Display reads directly from state, no separate maintenance
- **Thread Safety**: State modifications happen only in control task (100ms period)

#### FR-3.1.2: Control Principle (NEW - v2.0)
- **All Checks at Execution Time**: Do not pre-validate or pre-calculate
- **Unified Data Structure**: All state variables in one structure
- **No Redundant Logic**: Eliminate duplicate state tracking
- **Deferred Decision Making**: Decide actions based on current state, not predictions

---

### 3.2 PTC Heater Control Logic (NEW - v2.0)

#### FR-3.2.1: Operating Modes

**Mode 1: AUTO Mode (湿度自动控制)**
- **Control Logic**:
  - Read current humidity from sensor
  - Compare with target humidity threshold
  - If current humidity > target humidity: Enable PTC heater
  - If current humidity ≤ target humidity: Disable PTC heater
- **PID Control**:
  - Use PID to control heating intensity based on humidity error
  - Input: Target humidity - Current humidity
  - Output: PTC PWM (0-100%)
  - Goal: Maintain humidity at or below target threshold
- **Temperature Adjustment**: Target humidity adjustable via UP/DOWN buttons (or external commands)

**Mode 2: MANUAL Mode (手动开关)**
- **Control Logic**:
  - Simple ON/OFF control for PTC heater
  - ON: PTC PWM = 100% (full power)
  - OFF: PTC PWM = 0% (off)
- **Safety Constraints**:
  - Fan must be ON when PTC is ON (safety interlock)
  - Over-temperature protection still active

**Mode 3: LOCK Mode (锁定模式)**
- **Control Logic**:
  - Force PTC heater ON (PTC state = 1)
  - PTC PWM controlled by PID (not user-adjustable)
  - Temperature monitoring and safety active
- **Use Case**: Continuous heating operation

**Mode 4: READONLY Mode (只读模式)**
- **Control Logic**:
  - Force PTC heater OFF (PTC state = 0)
  - PTC PWM = 0% (always off)
  - Only monitoring: temperature, humidity, system status
- **Safety**: All safety checks still active (over-temperature detection, sensor failure)

#### FR-3.2.2: PTC PID Control Parameters (NEW - v2.0)
- **Control Variable**: Humidity (%RH)
- **Setpoint**: Target humidity threshold (e.g., 50%RH)
- **PID Parameters** (to be tuned):
  - Kp: Proportional gain
  - Ki: Integral gain
  - Kd: Derivative gain
- **Output Range**: 0-100% PWM

#### FR-3.2.3: Mode Switching Behavior
- **Short Press MODE Button**: Cycle modes (AUTO → MANUAL → READONLY → LOCK → AUTO)
- **Long Press MODE Button**: Toggle feature switch (ON/OFF)
- **Feature Switch OFF**: Forces READONLY mode, cannot enter AUTO/MANUAL/LOCK
- **Mode Persistence**: Mode state stored in unified data structure

---

### 3.3 Fan Control Logic (NEW - v2.0)

#### FR-3.3.1: Fan Safety Interlocks (Mandatory)

**Safety Constraint 1: PTC-Fan Interlock**
- **Rule**: PTC heater must NOT operate without fan at minimum speed
- **Implementation**:
  - If PTC PWM > 0 AND Fan PWM = 0: Force Fan PWM to minimum (e.g., 70%)
  - If PTC PWM = 0: Fan may be off or run based on temperature threshold

**Safety Constraint 2: Temperature Threshold Interlock**
- **Rule**: Box temperature higher than threshold must have fan on continuously
- **Implementation**:
  - Define temperature threshold (e.g., 60°C)
  - If current temperature > threshold: Force Fan PWM to minimum (e.g., 50%)
  - Override: This check takes precedence over all other fan control logic

#### FR-3.3.2: Fan PID Control (NEW - v2.0)

**Control Logic**:
- **Input**: Current temperature
- **Setpoint**: Temperature threshold (e.g., 60°C)
- **PID Parameters** (to be tuned):
  - Kp: Proportional gain
  - Ki: Integral gain (optional)
  - Kd: Derivative gain (optional)
- **Output Range**: 0-100% PWM

**Fan State Machine**:
```
IF (PTC is heating):
    Fan PID based on temperature (higher temp = higher fan speed)
    Minimum: 70% (safety interlock)

ELSE IF (Temperature > Threshold):
    Fan PID based on temperature (higher temp = higher fan speed)
    Minimum: 50% (threshold interlock)

ELSE:
    Fan = 0% (off)
```

**Behavior**:
- **During Heating**: Fan speed increases with temperature, minimum 70%
- **After Heating (Temp > Threshold)**: Fan continues at PID-controlled speed, minimum 50%
- **After Heating (Temp ≤ Threshold)**: Fan turns off

#### FR-3.3.3: Elimination of Cooldown Timer (NEW - v2.0)
- **Removed**: Fixed 60-second cooldown timer (FAN_COOLDOWN_DURATION_MS)
- **Replaced By**: Temperature threshold-based fan control
- **Rationale**:
  - Simplified logic (no timer state tracking)
  - More responsive (fan adjusts based on actual temperature)
  - Safer (fan runs as long as temperature is high)
  - Less code (no coolDownStartTime, coolDownActive, wasHeating variables)

---

### 3.4 Unified State Structure (NEW - v2.0)

#### FR-3.4.1: SystemState Definition

```cpp
struct SystemState {
    // Sensor readings
    float currentTemp;        // Current temperature (°C)
    float currentHumidity;    // Current humidity (%RH)

    // Control targets
    float targetHumidity;     // Target humidity threshold (%RH) - NEW
    float tempThreshold;      // Fan temperature threshold (°C) - NEW

    // PTC heater state
    OperatingMode mode;        // Operating mode (AUTO/MANUAL/LOCK/READONLY)
    uint8_t ptcPWM;           // PTC heater PWM (0-100)
    bool ptcEnabled;          // PTC heater enabled flag

    // Fan state
    uint8_t fanPWM;           // Fan PWM (0-100)

    // Feature switch
    bool featureEnabled;      // Feature switch state

    // Safety state
    SafetyEvent lastSafetyEvent;  // Last safety event
    bool safetyLocked;        // Safety lock active flag

    // Network state
    bool wifiConnected;
    bool mqttConnected;
};
```

#### FR-3.4.2: State Access Principles

**Read Access**:
- Display manager reads directly from SystemState
- Network manager reads directly from SystemState
- No caching or separate state maintenance

**Write Access**:
- Only control task modifies SystemState
- All modifications happen in ControlSystem::update() (100ms period)
- Atomic updates (no partial state)

**State Retrieval**:
- All getter methods read from SystemState
- No temporary variables or intermediate storage

---

### 3.5 Sensing System

#### FR-3.5.1: Temperature & Humidity Reading
- **Read frequency**: Every **100ms** (10Hz)
- **Sensor model**: SHT30 via I2C
- **I2C frequency**: 400 kHz (Fast Mode)
- **Error handling**: Detect and retry failed reads

#### FR-3.5.2: Sensor Failure Detection
- **Failure criterion**: **5 consecutive failed I2C reads**
- **Failure action**: Activate safety lock, disable PTC, notify user
- **Retry behavior**: Attempt recovery every 10 seconds after failure

---

### 3.6 Input System

#### FR-3.6.1: Button Handling
- **Polling frequency**: Every **100ms**
- **Debounce**: Software debounce with **20ms** threshold
- **Long press detection**: >1 second (for feature toggle)

#### FR-3.6.2: Button Functions
| Button | Short Press (<1s) | Long Press (>1s) |
|--------|-------------------|------------------|
| UP (GPIO3) | Increase target humidity (+5%RH) - disabled in LOCK/READONLY modes | Reserved |
| DOWN (GPIO4) | Decrease target humidity (-5%RH) - disabled in LOCK/READONLY modes | Reserved |
| MODE (GPIO5) | Cycle modes (AUTO → MANUAL → READONLY → LOCK) | Toggle feature switch (ON/OFF) |

#### FR-3.6.3: Operating Modes (Updated - v2.0)

**Mode 1: AUTO Mode (湿度自动控制)**
- **Control Logic**:
  - Compare current humidity with target humidity
  - Use PID to control PTC heating intensity
  - Fan speed controlled by temperature (PID)
- **Adjustable**: Target humidity (30-70%RH) via UP/DOWN buttons
- **Safety**: All safety mechanisms active

**Mode 2: MANUAL Mode (手动开关)**
- **Control Logic**:
  - Simple ON/OFF for PTC heater
  - ON: PTC at 100% PWM
  - OFF: PTC at 0% PWM
- **Safety**: Fan interlock, over-temperature protection active

**Mode 3: LOCK Mode (锁定模式)**
- **Control Logic**:
  - Force PTC heater ON (state = 1)
  - PTC controlled by humidity PID
  - No user adjustments allowed
- **Safety**: All safety mechanisms active

**Mode 4: READONLY Mode (只读模式)**
- **Control Logic**:
  - Force PTC heater OFF (state = 0)
  - PTC PWM = 0% always
  - Only monitoring: temperature, humidity, status
- **Safety**: Over-temperature detection, sensor failure still active
- **Fan**: May run based on temperature threshold (interlock)

**Mode Cycling:**
- MODE button short press: AUTO → MANUAL → READONLY → LOCK → AUTO
- MODE button long press: Toggles feature enable/disable (ON: can enter AUTO/MANUAL modes; OFF: READONLY mode only)

**Feature Switch:**
- ON (default): Allows operation in AUTO and MANUAL modes
- OFF: Forces READONLY mode, disables PTC heating
- Long press MODE button to toggle

---

### 3.7 Network System

#### FR-3.7.1: WiFi Connectivity
- **Auto-reconnect**: Automatic reconnection on disconnect
- **Reconnect interval**: 10 seconds
- **Credentials**: Provided via build_flags (WIFI_SSID, WIFI_PASSWORD)
- **Connection timeout**: 30 seconds

#### FR-3.7.2: MQTT Communication
- **Protocol**: MQTT 3.1.1 over TLS (optional)
- **Credentials**: Provided via build_flags (MQTT_HOST, MQTT_PORT, MQTT_USER, MQTT_PASS)
- **QoS Level**: 1 (at least once) for commands, 0 for telemetry

#### FR-3.7.3: MQTT Topics (Updated - v2.0)

| Topic Type | Pattern | Direction |
|------------|---------|-----------|
| State | `smart-drying/{device_id}/state` | Publish |
| Command | `smart-drying/{device_id}/command` | Subscribe |
| Attributes | `smart-drying/{device_id}/attributes` | Publish |
| Availability | `smart-drying/{device_id}/availability` | Publish |

**State Payload (Updated):**
```json
{
  "temperature": 45.5,
  "humidity": 65.2,
  "target_humidity": 50.0,    // NEW
  "ptc_power": 75,            // NEW (replaces heater_power)
  "fan_power": 80,
  "ptc_state": "ON",          // NEW (ON/OFF)
  "mode": "AUTO"
}
```

#### FR-3.7.4: Home Assistant Auto-Discovery (Updated)
- **Discovery topic**: `homeassistant/climate/smart-drying-{device_id}/config`
- **Payload**: JSON configuration with:
  - `device` info (name, model, manufacturer)
  - `min_humidity`: 30 (NEW)
  - `max_humidity`: 70 (NEW)
  - `humidity_step`: 5 (NEW)
  - `modes`: `["auto", "manual", "off"]`
  - `power_command_topic`
  - `target_humidity_command_topic` (NEW)
  - `temperature_state_topic`
  - `current_humidity_topic` (NEW)
- **Retain**: TRUE for discovery payload
- **Trigger**: Publish on startup and HA availability change

---

### 3.8 Display System (Updated - v2.0)

#### FR-3.8.1: OLED Display Layout (Updated)

**Normal Mode (AUTO/MANUAL/LOCK):**
```
Line 1: Temp: 45.5°C  Hum: 65.2%
Line 2: Target: 50%RH PTC: 75%   // NEW
Line 3: Fan: 80%  Thresh: 60°C   // NEW
Line 4: WiFi: OK MQTT: OK [AUTO]
```

**READONLY Mode:**
```
Line 1: Temp: 45.5°C  Hum: 65.2%
Line 2: --- READ ONLY MODE ---
Line 3: Feature: ON/OFF
Line 4: WiFi: OK MQTT: OK [READ]
```

#### FR-3.8.2: Display Content by Line (Updated)
| Line | Content | Format | READONLY Mode |
|------|---------|--------|---------------|
| L1 | Current temp/humidity | `Temp: XX.X°C  Hum: XX.X%` | Same |
| L2 | Target humidity / PTC PWM | `Target: XX%RH PTC: XX%` | `--- READ ONLY MODE ---` |
| L3 | Fan PWM / Temp threshold | `Fan: XX%  Thresh: XX°C` | `Feature: ON/OFF` |
| L4 | Status indicators | `WiFi: XX MQTT: XX [MODE]` | Same, shows `[READ]` |

#### FR-3.8.3: Update Frequency
- **Refresh rate**: Every **500ms** (2Hz)
- **Library**: U8g2 (SSD1306 128x64 driver)
- **I2C address**: 0x3C

---

## 4. Safety Requirements

### 4.1 Temperature Limits

#### SR-4.1.1: Operating Range
- **Box temperature limit**: Maximum 75°C (safety lock)
- **Fan temperature threshold**: Default 60°C (configurable)
- **Valid temperature range**: -10°C to 85°C (sensor validation)

#### SR-4.1.2: Valid Sensor Range
- **Valid temperature range**: -10°C to 85°C
- **Valid humidity range**: 0% to 100%
- **Action**: Treat as sensor failure if outside range for 2 consecutive reads

#### SR-4.1.3: Over-Temperature Protection
- **Critical threshold**: >75°C (TEMP_CRITICAL_C)
- **Action**: Immediate PTC shutdown, safety lock activation, mode set to LOCK
- **Notification**: Visual on OLED, MQTT alert
- **Recovery**: Manual reset via MODE button or MQTT command

### 4.2 Sensor Safety

#### SR-4.2.1: Sensor Failure Detection
- **Consecutive failure threshold**: 5 failed reads
- **Action**: Immediate PTC shutdown, safety lock
- **Recovery**: Attempt reconnection every 10 seconds, auto-unlock after successful read

#### SR-4.2.2: Out-of-Range Detection
- **Valid temperature range**: -10°C to 85°C (TEMP_VALID_MIN_C, TEMP_VALID_MAX_C)
- **Valid humidity range**: 0% to 100%
- **Action**: Treat as sensor failure if outside range for 2 consecutive reads

### 4.3 Fan Safety (Updated - v2.0)

#### SR-4.3.1: PTC-Fan Interlock (Mandatory)
- **Rule**: PTC heater must NOT operate without fan at minimum speed
- **Minimum fan speed**: 70% PWM when PTC is active (>0% PWM)
- **Implementation**: Check PTC PWM > 0 AND Fan PWM = 0, force Fan to 70%
- **Violation**: System error, PTC disabled

#### SR-4.3.2: Temperature Threshold Interlock (NEW - v2.0)
- **Rule**: Box temperature higher than threshold must have fan on
- **Temperature threshold**: 60°C (configurable, TEMP_THRESHOLD_C)
- **Minimum fan speed**: 50% PWM when temperature > threshold
- **Implementation**: Check temperature > threshold, force Fan to 50%
- **Override**: Takes precedence over all other fan control logic

### 4.4 Power Safety

#### SR-4.4.1: Watchdog Timer
- **Watchdog timeout**: 5 seconds
- **Action**: System reset if watchdog not fed
- **Task**: All FreeRTOS tasks (taskControl, taskNetwork, taskDisplay) must feed watchdog

#### SR-4.4.2: Brownout Protection
- Enable ESP32-C3 brownout detector (2.5V threshold)
- System reset on brownout

---

## 5. Non-Functional Requirements

### 5.1 Performance

| Metric | Target |
|--------|--------|
| Humidity control accuracy | ±5%RH |
| Temperature control accuracy | ±1°C |
| Response time (button to action) | <200ms |
| Network reconnection time | <30s |
| Display refresh rate | 2 Hz (500ms) |
| Sensor read latency | <50ms |
| CPU usage | <3% |
| Control loop jitter | <5ms (100ms period) |

### 5.2 Reliability

| Metric | Target |
|--------|--------|
| MTBF (Mean Time Between Failures) | >1000 hours |
| Uptime (excluding network issues) | >99.9% |
| Data loss tolerance | State saved to NVS (future) |

### 5.3 Scalability

- Support for multiple units via unique device IDs
- Configurable via build_flags without code changes
- Modular design allows feature additions

### 5.4 Maintainability

- Zero magic numbers (all constants in config.h)
- Clear separation of concerns (one module per responsibility)
- Comments on complex logic
- Serial logging with timestamps for debugging
- Unified state structure (single source of truth)

### 5.5 Usability

- Intuitive button controls
- Clear OLED status display
- Automatic Home Assistant discovery (no manual configuration)
- Graceful degradation when network unavailable

---

## 6. Software Architecture Requirements (Updated - v2.0)

### 6.1 FreeRTOS Task Structure

| Task Name | Priority | Stack Size | Period | Responsibility | Watchdog |
|-----------|----------|------------|--------|----------------|-----------|
| Task_Control | 5 | 4KB | 100ms | Sensing, control, input, actuator | Must feed |
| Task_Network | 3 | 8KB | Asynchronous | WiFi, MQTT, state publishing | Must feed |
| Task_Display | 2 | 4KB | 500ms | OLED rendering | Must feed |

### 6.2 Module Responsibilities (Updated - v2.0)

| Module | File | Responsibilities |
|--------|------|-------------------|
| Global Config | `config.h` | Constants, pin definitions, thresholds, MQTT topics |
| Display Manager | `DisplayManager.h/.cpp` | U8g2 initialization, UI layout, refresh logic (reads from SystemState) |
| Network Manager | `NetworkManager.h/.cpp` | WiFi state machine, MQTT client, HA discovery, JSON (reads from SystemState) |
| Control System | `ControlSystem.h/.cpp` | Humidity PID control, PTC control, fan PID control, unified state management |
| Input Handler | `InputHandler.h/.cpp` | Button debouncing, state machine, event generation |
| Safety Guard | `SafetyGuard.h/.cpp` | Sensor monitoring, temperature limits, lock management, retry logic |
| Main | `main.cpp` | Hardware init, FreeRTOS task creation, event loop |

### 6.3 Data Flow (Updated - v2.0)

```
[I2C: SHT30] → Task_Control → Update SystemState
                                     ↓
[Buttons: GPIO3/4/5] → [InputHandler] → Task_Control → Update SystemState
                                     ↓
Task_Control → [ControlSystem] → [PID: Humidity] → [PWM: PTC]
                                     ↓
Task_Control → [ControlSystem] → [PID: Fan] → [PWM: Fan]
                                     ↓
Task_Control → [SafetyGuard] → SystemState.safetyLocked
                                     ↓
Task_Display → [DisplayManager] → Read SystemState → [OLED: 128x64]
                                     ↓
Task_Network → [NetworkManager] → Read SystemState → [MQTT] → Home Assistant
```

### 6.4 Control Logic Flow (Updated - v2.0)

```
┌─────────────────────────────────────────────────────────────────┐
│                    Control Loop (100ms)                       │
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
                │  Safety Guard Check  │
                │  (Lock if needed)    │
                └──────────────────────┘
                           │
                           ▼
                ┌──────────────────────┐
                │  PTC Control Logic  │
                │  (Based on Mode)    │
                │  - AUTO: Humidity PID│
                │  - MANUAL: ON/OFF   │
                │  - LOCK: Always ON  │
                │  - READONLY: OFF    │
                └──────────────────────┘
                           │
                           ▼
                ┌──────────────────────┐
                │  Fan Control Logic   │
                │  (Safety Interlocks) │
                │  1. Temp > Threshold?│
                │  2. PTC > 0?        │
                │  3. PID Control     │
                └──────────────────────┘
                           │
                           ▼
                ┌──────────────────────┐
                │  Update SystemState  │
                │  (Single source)     │
                └──────────────────────┘
                           │
                           ▼
                ┌──────────────────────┐
                │  Process Inputs     │
                │  (Buttons)          │
                └──────────────────────┘
```

---

## 7. Interface Requirements

### 7.1 External Interfaces

#### WiFi
- SSID and password via build_flags: `-DWIFI_SSID="xxx" -DWIFI_PASSWORD="xxx"`
- DHCP client enabled by default

#### MQTT
- Broker config via build_flags: `-DMQTT_HOST="xxx" -DMQTT_PORT=1883 -DMQTT_USER="xxx" -DMQTT_PASS="xxx"`
- Auto-reconnect enabled

### 7.2 Internal Interfaces

#### I2C Bus
- Shared between SHT30 and OLED
- 400 kHz clock
- Error handling with retries

#### GPIO
- PWM outputs: GPIO1 (PTC), GPIO2 (fan)
- Digital inputs: GPIO3 (UP), GPIO4 (DOWN), GPIO5 (MODE)
- Internal pull-up enabled on all button GPIOs

---

## 8. Compliance & Standards

### 8.1 Coding Standards

| Requirement | Details |
|-------------|---------|
| Zero magic numbers | All constants defined in config.h |
| Commenting | Complex logic must be explained |
| Logging | Serial output with `[HH:MM:SS]` timestamp prefix |
| Naming | CamelCase for classes, snake_case for variables, MACRO_CASE for constants |
| Watchdog | All tasks must call esp_task_wdt_reset() |
| Unified State | Single SystemState structure for all state |

### 8.2 PlatformIO Requirements

```ini
[env:esp32-c3]
platform = espressif32
board = esp32-c3-devkitm-1
framework = arduino
build_flags =
    -DWIFI_SSID="your_wifi"
    -DWIFI_PASSWORD="your_password"
    -DMQTT_HOST="mqtt.example.com"
    -DMQTT_PORT=1883
    -DMQTT_USER="user"
    -DMQTT_PASS="password"
lib_deps =
    adafruit/Adafruit BusIO @ ^1.16.1
    adafruit/Adafruit SHT31 Library @ ^2.2.2
    olikraus/U8g2 @ ^2.35.7
    knolleary/PubSubClient @ ^2.8.0
```

---

## 9. Acceptance Criteria (Updated - v2.0)

### 9.1 Functional Tests

- [ ] Humidity reaches target within ±5%RH
- [ ] PTC responds to humidity changes in AUTO mode
- [ ] PTC ON/OFF works in MANUAL mode
- [ ] PTC stays ON in LOCK mode
- [ ] PTC stays OFF in READONLY mode
- [ ] Fan runs at ≥70% when PTC active (safety interlock)
- [ ] Fan runs at ≥50% when temperature > threshold (interlock)
- [ ] Fan turns off when PTC off AND temperature ≤ threshold
- [ ] Buttons respond to single-press events (<200ms)
- [ ] OLED displays all 4 lines correctly
- [ ] WiFi auto-reconnects within 30 seconds
- [ ] MQTT publishes state every 5 seconds on change
- [ ] Home Assistant discovers device automatically
- [ ] Target humidity adjustable 30-70% via buttons
- [ ] Target humidity adjustable via HA UI
- [ ] MODE button short press cycles: AUTO → MANUAL → READONLY → LOCK → AUTO
- [ ] MODE button long press toggles feature switch (ON ↔ OFF)
- [ ] Feature switch OFF forces READONLY mode
- [ ] Feature switch OFF disables PTC heating
- [ ] READONLY mode disables UP/DOWN buttons
- [ ] READONLY mode forces PTC off
- [ ] READONLY mode shows "READ ONLY MODE" on display
- [ ] Safety lock disables PTC immediately
- [ ] All tasks feed watchdog periodically
- [ ] SystemState is single source of truth
- [ ] No temporary state variables in control logic
- [ ] Display reads directly from SystemState

### 9.2 Safety Tests

- [ ] PTC shuts down when temperature >75°C
- [ ] PTC shuts down on 5 consecutive sensor failures
- [ ] PTC shuts down if temp outside -10°C to 85°C range
- [ ] PTC never activates without fan at ≥70%
- [ ] Fan runs when temperature > threshold
- [ ] Safety lock requires manual reset after fault
- [ ] Sensor recovery attempts every 10 seconds

### 9.3 Performance Tests

- [ ] Humidity control accuracy: ±5%RH
- [ ] Temperature control accuracy: ±1°C
- [ ] Sensor read latency: <50ms
- [ ] Button response time: <200ms
- [ ] Display refresh rate: 2 Hz
- [ ] FreeRTOS tasks never miss deadlines
- [ ] WiFi reconnect timing: 10 seconds between attempts
- [ ] CPU usage: <3%
- [ ] Control loop jitter: <5ms

---

## 10. Future Enhancements (Out of Scope)

- NVS-based persistent configuration
- Web UI for setup
- OTA firmware updates
- Multiple drying profiles
- Humidity-based auto-stop with hysteresis
- Energy consumption monitoring
- RGB status LED
- Sound feedback
- Timer-based operation

---

**Document Version:** 2.0
**Last Updated:** 2026-03-16
**Status:** Major Redesign - Humidity-Based Control
**Changes from v1.6:**
- **控制逻辑重构 (NEW - v2.0)**: 从温度控制改为湿度控制
  - 添加 FR-3.2: PTC 加热器控制逻辑（湿度基础）
  - 添加 FR-3.3: 风扇控制逻辑（温度阈值基础）
  - 删除基于温度的 PTC 控制逻辑
  - 删除风扇 cooldown 定时器逻辑
  - 删除 FAN_COOLDOWN_DURATION_MS, coolDownStartTime, coolDownActive, wasHeating 变量
- **统一状态管理 (NEW - v2.0)**:
  - 添加 FR-3.1: 统一状态架构
  - 添加 FR-3.4: 统一状态结构定义
  - 删除临时变量，所有状态存储在 SystemState 结构中
  - 显示直接从 SystemState 读取，无需单独维护
- **安全约束更新 (NEW - v2.0)**:
  - 添加 SR-4.3.2: 温度阈值互锁（风扇在温度 > 阈值时必须运行）
  - 更新 SR-4.3.1: PTC-风扇互锁（PTC 开启时风扇必须运行）
  - 添加温度阈值常量 TEMP_THRESHOLD_C（默认 60°C）
- **显示和 UI 更新 (NEW - v2.0)**:
  - 更新 FR-3.8: 显示布局（显示目标湿度、PTC 状态、温度阈值）
  - 更新按钮功能（调整目标湿度而非温度）
  - 更新 MQTT 主题和负载（target_humidity 替代 target_temperature）
  - 更新 Home Assistant 发现配置（min_humidity, max_humidity, humidity_step）
- **文件清理 (NEW - v2.0)**:
  - 删除冗余逻辑和文件（详见 REFACTOR_PLAN.md）
  - 保留核心功能代码
  - 简化代码结构

**文档状态：**
- ✅ REQUIREMENTS.md - 详细需求规格（已完成）
- ⏳ PLAN.md - 实现计划（进行中）
- ⏳ REFACTOR_PLAN.md - 重构计划（进行中）
