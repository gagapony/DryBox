# PLAN.md - Smart Drying Module Implementation Plan

**Project:** Smart Drying Module (智能烘干模组)
**MCU:** ESP32-C3
**Date:** 2026-03-16
**Version:** 2.0

---

## 1. Implementation Strategy (Updated - v2.0)

### 1.1 Development Approach
- **Incremental Development**: Build and test modules incrementally
- **Test-Driven**: Unit tests for each module before integration
- **Bottom-Up**: Start with low-level drivers, build up to application logic
- **Mock-Based**: Use mocks for external dependencies (WiFi, MQTT) during testing
- **State-Driven**: All control logic based on unified SystemState structure

### 1.2 Development Phases (Updated - v2.0)

| Phase | Duration | Purpose | Deliverables |
|-------|----------|---------|--------------|
| Phase 1 | Foundation | Hardware abstraction, build system setup | PlatformIO config, pin definitions |
| Phase 2 | Drivers | I2C, PWM, GPIO drivers | Sensor read, PWM control, button input |
| Phase 3 | Core Logic | Humidity PID, state machine, safety | Humidity control, safety guard |
| Phase 4 | UI | OLED display, button handling | Display manager, input handler |
| Phase 5 | Network | WiFi, MQTT, HA discovery | Network manager, MQTT client |
| Phase 6 | Integration | FreeRTOS tasks, coordination | Complete firmware |
| Phase 7 | Refactoring | Remove redundant logic, clean up files | Simplified codebase |
| Phase 8 | Testing | System testing, validation | Test reports, bug fixes |
| Phase 9 | Documentation | User guide, API docs | Final documentation |

---

## 2. Phase 1: Foundation (Day 1)

### 2.1 Objectives
- Set up PlatformIO environment
- Define project structure
- Create configuration constants
- Set up logging infrastructure

### 2.2 Tasks

#### Task 1.1: PlatformIO Configuration
**File:** `platformio.ini`

**Implementation:**
```ini
[env:esp32-c3]
platform = espressif32
board = esp32-c3-devkitm-1
framework = arduino
monitor_speed = 115200
build_flags =
    -DWIFI_SSID="${WIFI_SSID}"
    -DWIFI_PASSWORD="${WIFI_PASSWORD}"
    -DMQTT_HOST="${MQTT_HOST}"
    -DMQTT_PORT="${MQTT_PORT}"
    -DMQTT_USER="${MQTT_USER}"
    -DMQTT_PASS="${MQTT_PASS}"
    -DARDUINO_USB_MODE=1
    -DARDUINO_USB_CDC_ON_BOOT=1
lib_deps =
    adafruit/Adafruit BusIO @ ^1.16.1
    adafruit/Adafruit SHT31 Library @ ^2.2.2
    olikraus/U8g2 @ ^2.35.7
    knolleary/PubSubClient @ ^2.8.0
```

#### Task 1.2: Project Structure
**Action:** Create directory structure
```
smart-drying-module/
├── src/
│   ├── config.h
│   ├── PIDController.h
│   ├── PIDController.cpp
│   ├── I2CDriver.h
│   ├── I2CDriver.cpp
│   ├── SHT30Driver.h
│   ├── SHT30Driver.cpp
│   ├── PWMDriver.h
│   ├── PWMDriver.cpp
│   ├── ButtonDriver.h
│   ├── ButtonDriver.cpp
│   ├── DisplayManager.h
│   ├── DisplayManager.cpp
│   ├── NetworkManager.h
│   ├── NetworkManager.cpp
│   ├── ControlSystem.h
│   ├── ControlSystem.cpp
│   ├── SafetyGuard.h
│   ├── SafetyGuard.cpp
│   ├── InputHandler.h
│   ├── InputHandler.cpp
│   └── main.cpp
├── include/
├── test/
├── platformio.ini
├── REQUIREMENTS.md
├── PLAN.md
├── REFACTOR_PLAN.md
└── README.md
```

#### Task 1.3: Configuration Header (Updated - v2.0)
**File:** `src/config.h`

**Key Constants:**
```cpp
// ============================================================================
// PIN DEFINITIONS
// ============================================================================

#define PIN_I2C_SDA            8
#define PIN_I2C_SCL            9
#define PIN_PTC_PWM            1      // Renamed from PIN_HEATER_PWM
#define PIN_FAN_PWM            2
#define PIN_BTN_UP             3
#define PIN_BTN_DOWN           4
#define PIN_BTN_MODE           5

// ============================================================================
// I2C SETTINGS
// ============================================================================

#define I2C_FREQ_HZ            400000

// ============================================================================
// PWM SETTINGS
// ============================================================================

#define PWM_FREQ_PTC_HZ        200    // Renamed from PWM_FREQ_HEATER_HZ
#define PWM_FREQ_FAN_HZ        500
#define PWM_RESOLUTION_BITS    8
#define PWM_MAX_VALUE          ((1 << PWM_RESOLUTION_BITS) - 1)

// ============================================================================
// HUMIDITY CONSTANTS (NEW - v2.0)
// ============================================================================

// Target humidity range (user adjustable)
#define HUMIDITY_MIN_PCT       30.0f  // 30%RH minimum
#define HUMIDITY_MAX_PCT       70.0f  // 70%RH maximum
#define HUMIDITY_DEFAULT_PCT   50.0f  // 50%RH default
#define HUMIDITY_STEP_PCT      5.0f   // 5%RH per button press

// ============================================================================
// TEMPERATURE CONSTANTS (ALL IN °C)
// ============================================================================

// Fan temperature threshold (NEW - v2.0)
#define TEMP_THRESHOLD_C       60.0f  // Fan runs when >60°C

// Safety thresholds
#define TEMP_CRITICAL_C        75.0f
#define TEMP_CRITICAL_MARGIN_C  0.1f

// Valid sensor reading range
#define TEMP_VALID_MIN_C      -10.0f
#define TEMP_VALID_MAX_C       85.0f
#define TEMP_VALID_HUMIDITY_MIN_PCT  0.0f
#define TEMP_VALID_HUMIDITY_MAX_PCT  100.0f

// ============================================================================
// PID CONSTANTS (Humidity PTC Control - NEW - v2.0)
// ============================================================================

#define PTC_PID_KP             1.0f   // Proportional gain for PTC
#define PTC_PID_KI             0.1f   // Integral gain for PTC
#define PTC_PID_KD             0.0f   // Derivative gain for PTC (optional)
#define PTC_PID_OUTPUT_MIN     0
#define PTC_PID_OUTPUT_MAX     100

// ============================================================================
// FAN PID CONSTANTS (NEW - v2.0)
// ============================================================================

#define FAN_PID_KP             1.5f   // Proportional gain for fan control
#define FAN_PID_KI             0.0f   // Integral gain (not needed for fan)
#define FAN_PID_KD             0.2f   // Derivative gain for smooth response
#define FAN_PID_OUTPUT_MIN     0
#define FAN_PID_OUTPUT_MAX     100

// ============================================================================
// SOFT START (KEPT - v2.0)
// ============================================================================

#define SOFT_START_DURATION_MS 3000

// ============================================================================
// FAN SETTINGS (UPDATED - v2.0)
// ============================================================================

#define FAN_MIN_PERCENT_PTC_ACTIVE      70  // Minimum when PTC is on
#define FAN_MIN_PERCENT_TEMP_THRESHOLD  50  // Minimum when temp > threshold

// REMOVED: FAN_COOLDOWN_DURATION_MS, FAN_COOLDOWN_PWM_PERCENT
// REASON: Cooldown logic removed, replaced by temperature threshold control

// ============================================================================
// SAFETY THRESHOLDS
// ============================================================================

#define SENSOR_FAILURE_THRESHOLD      5
#define SENSOR_RECOVERY_INTERVAL_MS   10000  // 10 seconds
#define SENSOR_OUT_OF_RANGE_THRESHOLD 2
#define STABLE_READS_THRESHOLD        10

// ============================================================================
// TASK PRIORITIES
// ============================================================================

#define TASK_PRIORITY_CONTROL         5
#define TASK_PRIORITY_NETWORK         3
#define TASK_PRIORITY_DISPLAY         2

// ============================================================================
// TASK STACK SIZES
// ============================================================================

#define TASK_STACK_CONTROL           4096
#define TASK_STACK_NETWORK           8192
#define TASK_STACK_DISPLAY           4096

// ============================================================================
// TASK PERIODS
// ============================================================================

#define TASK_PERIOD_CONTROL_MS       100
#define TASK_PERIOD_DISPLAY_MS       500
#define TASK_PERIOD_HEARTBEAT_MS     60000
#define TASK_PERIOD_REPORT_MS        5000

// ============================================================================
// WATCHDOG SETTINGS
// ============================================================================

#define WATCHDOG_TIMEOUT_SEC         5

// ============================================================================
// WIFI SETTINGS
// ============================================================================

#define WIFI_RECONNECT_INTERVAL_MS   10000  // 10 seconds
#define WIFI_CONNECTION_TIMEOUT_MS   30000  // 30 seconds

// ============================================================================
// MQTT SETTINGS
// ============================================================================

#define MQTT_BASE_TOPIC              "smart-drying"
#define MQTT_STATE_TOPIC             "state"
#define MQTT_COMMAND_TOPIC           "command"
#define MQTT_ATTRIBUTES_TOPIC        "attributes"
#define MQTT_AVAILABILITY_TOPIC      "availability"
#define MQTT_QOS_STATE               1
#define MQTT_QOS_COMMAND             1
#define MQTT_RECONNECT_ATTEMPT_DELAY_MS  5000

// Home Assistant Discovery (UPDATED - v2.0)
#define HA_DISCOVERY_TOPIC_TEMPLATE  "homeassistant/climate/smart-drying-%s/config"

// ============================================================================
// JSON BUFFER SIZES
// ============================================================================

#define JSON_BUFFER_SIZE_STATE       512
#define JSON_BUFFER_SIZE_ATTRIBUTES  256
#define JSON_BUFFER_SIZE_COMMAND     256
#define JSON_BUFFER_SIZE_DISCOVERY   1024
#define JSON_BUFFER_SIZE_CMD         128

// ============================================================================
// PERCENTAGE CONSTANTS
// ============================================================================

#define PERCENT_MAX                  100

// ============================================================================
// DISPLAY SETTINGS
// ============================================================================

#define DISPLAY_WIDTH                128
#define DISPLAY_HEIGHT               64
#define DISPLAY_LINE_MAX_LEN         32
#define DISPLAY_LINE_X               0
#define DISPLAY_LINE_Y1              10
#define DISPLAY_LINE_Y2              24
#define DISPLAY_LINE_Y3              38
#define DISPLAY_LINE_Y4              52
#define DISPLAY_MSG_Y1               15
#define DISPLAY_MSG_Y2               30
#define DEGREE_SYMBOL                247

// ============================================================================
// SENSOR SETTINGS
// ============================================================================

#define SHT30_ADDR                   0x44
#define OLED_ADDR                    0x3C

// ============================================================================
// BUTTON SETTINGS
// ============================================================================

#define BUTTON_DEBOUNCE_MS           20
#define BUTTON_LONG_PRESS_MS         1000
#define NUM_BUTTONS                  3

// Button indices
enum ButtonIndex {
    BTN_IDX_UP = 0,
    BTN_IDX_DOWN = 1,
    BTN_IDX_MODE = 2
};

// ============================================================================
// LOGGING SETTINGS
// ============================================================================

#define LOG_TIME_STR_SIZE           9
#define LOG_MESSAGE_MAX_LEN         256

// ============================================================================
// OPERATING MODES
// ============================================================================

enum OperatingMode {
    MODE_AUTO = 0,
    MODE_MANUAL = 1,
    MODE_LOCK = 2,
    MODE_READONLY = 3
};

// Mode names
#define MODE_NAME_AUTO              "AUTO"
#define MODE_NAME_MANUAL            "MANUAL"
#define MODE_NAME_LOCK              "LOCK"
#define MODE_NAME_READONLY          "READ"

// Number of operating modes
#define NUM_MODES                   4

// Feature switch names
#define MODE_NAME_FEATURE_OFF        "OFF"
#define MODE_NAME_FEATURE_ON         "ON"

// ============================================================================
// SAFETY EVENTS
// ============================================================================

enum SafetyEvent {
    SAFETY_NONE = 0,
    SAFETY_OVERTEMP,
    SAFETY_SENSOR_FAILURE,
    SAFETY_TEMP_RISE_FAILURE,
    SAFETY_OUT_OF_RANGE
};

// ============================================================================
// INPUT EVENTS
// ============================================================================

enum InputEvent {
    INPUT_NONE = 0,
    INPUT_UP_PRESS,
    INPUT_DOWN_PRESS,
    INPUT_MODE_PRESS,
    INPUT_UP_LONG_PRESS,
    INPUT_DOWN_LONG_PRESS,
    INPUT_MODE_LONG_PRESS
};
```

**Acceptance Criteria:**
- [ ] PlatformIO builds successfully
- [ ] config.h compiles without errors
- [ ] All constants are documented
- [ ] Zero magic numbers in code
- [ ] Humidity constants added (HUMIDITY_MIN_PCT, etc.)
- [ ] Temperature threshold added (TEMP_THRESHOLD_C)
- [ ] Cooldown constants removed (FAN_COOLDOWN_DURATION_MS, etc.)

---

## 3. Phase 2: Drivers (Day 2)

### 3.1 Objectives
- Implement I2C driver for SHT30 and OLED
- Implement PWM drivers for PTC and fan
- Implement GPIO driver for buttons

### 3.2 Tasks

#### Task 2.1: I2C Driver
**File:** `src/I2CDriver.h/.cpp`

**Functions:**
```cpp
class I2CDriver {
public:
    static void init();
    static bool write(uint8_t addr, const uint8_t* data, size_t len);
    static bool read(uint8_t addr, uint8_t* data, size_t len);
    static bool writeRead(uint8_t addr, const uint8_t* wdata, size_t wlen,
                          uint8_t* rdata, size_t rlen);
};
```

**Acceptance Criteria:**
- [ ] I2C bus initializes at 400 kHz
- [ ] SHT30 responds on I2C scan
- [ ] OLED responds on I2C scan

#### Task 2.2: SHT30 Sensor Driver
**File:** `src/SHT30Driver.h/.cpp`

**Functions:**
```cpp
class SHT30Driver {
public:
    static void init();
    static bool readTemperatureHumidity(float& tempC, float& humidity);
    static bool isConnected();
    static void reinit();  // For recovery after failure
};
```

**Acceptance Criteria:**
- [ ] Reads temperature and humidity successfully
- [ ] Returns false on I2C error
- [ ] Temperature within expected range (20-30°C at room temp)
- [ ] Humidity within expected range (30-70% at room temp)

#### Task 2.3: PWM Driver (Updated - v2.0)
**File:** `src/PWMDriver.h/.cpp`

**Functions:**
```cpp
class PWMDriver {
public:
    static void init();
    static void setPTCPWM(uint8_t percent);  // Renamed from setHeaterPWM
    static void setFanPWM(uint8_t percent);
    static uint8_t getPTCPWM();             // Renamed from getHeaterPWM
    static uint8_t getFanPWM();
private:
    static uint8_t ptcPWM;
    static uint8_t fanPWM;
};
```

**Acceptance Criteria:**
- [ ] PTC PWM frequency is 200 Hz
- [ ] Fan PWM frequency is 500 Hz
- [ ] PWM output scales 0-100% correctly
- [ ] LED PWM visible on oscilloscope/multimeter

#### Task 2.4: Button Input Driver
**File:** `src/ButtonDriver.h/.cpp`

**Functions:**
```cpp
struct ButtonState {
    bool pressed;
    bool justPressed;
    bool justReleased;
    unsigned long pressDurationMs;
};

class ButtonDriver {
public:
    static void init();
    static void update();
    static ButtonState getButtonState(uint8_t pin);
private:
    static void debounceButton(uint8_t pin);
    static bool lastState[3];
    static bool currentState[3];
    static unsigned long lastDebounceTime[3];
    static unsigned long pressStartTime[3];
};
```

**Acceptance Criteria:**
- [ ] Buttons respond to press events
- [ ] Debounce works correctly (20ms threshold)
- [ ] justPressed/justReleased flags set correctly
- [ ] Press duration tracked accurately

---

## 4. Phase 3: Core Logic (Day 3-4)

### 4.1 Objectives
- Implement PID controller
- Implement unified SystemState structure
- Implement humidity-based PTC control
- Implement temperature-based fan control
- Implement safety guard with retry logic
- Implement mode management

### 4.2 Tasks

#### Task 3.1: PID Controller
**File:** `src/PIDController.h/.cpp`

**Functions:**
```cpp
class PIDController {
public:
    PIDController(float kp, float ki, float kd, float min, float max);
    float compute(float setpoint, float input);
    void reset();
    void setTunings(float kp, float ki, float kd);
private:
    float kp, ki, kd;
    float min, max;
    float lastInput;
    float integral;
    unsigned long lastTime;
};
```

**Acceptance Criteria:**
- [ ] PID output clamped to min/max
- [ ] Integral windup prevented
- [ ] Reset clears accumulated error
- [ ] Tested with simulated data

#### Task 3.2: Unified SystemState Structure (NEW - v2.0)
**File:** `src/ControlSystem.h`

**Definition:**
```cpp
struct SystemState {
    // Sensor readings
    float currentTemp;
    float currentHumidity;

    // Control targets
    float targetHumidity;     // NEW - humidity setpoint
    float tempThreshold;      // NEW - fan temperature threshold

    // PTC heater state
    OperatingMode mode;
    uint8_t ptcPWM;          // Renamed from heaterPWM
    bool ptcEnabled;

    // Fan state
    uint8_t fanPWM;

    // Feature switch
    bool featureEnabled;

    // Safety state
    SafetyEvent lastSafetyEvent;
    bool safetyLocked;

    // Network state
    bool wifiConnected;
    bool mqttConnected;
};
```

**Acceptance Criteria:**
- [ ] SystemState compiles without errors
- [ ] All fields are necessary and non-redundant
- [ ] No temporary variables in control logic
- [ ] Single source of truth for all state

#### Task 3.3: Control System Module (Updated - v2.0)
**File:** `src/ControlSystem.h/.cpp`

**Functions:**
```cpp
class ControlSystem {
public:
    static void init();
    static void update(SystemState& state);  // Takes state reference
    static const SystemState& getState();    // Get current state
    static float getTargetHumidity();
    static void setTargetHumidity(float humidityPct);
    static uint8_t getPTCPWM();
    static uint8_t getFanPWM();
    static void enablePTC(bool enable);
    static bool isPTCEnabled();
    static void startSoftStart();
    static bool isSoftStartActive();
    static OperatingMode getMode();
    static void setMode(OperatingMode mode);
    static bool isFeatureEnabled();
    static void setFeatureEnabled(bool enabled);
private:
    static SystemState state;  // Unified state structure
    static PIDController ptcPID;  // Humidity-based PTC control
    static PIDController fanPID;  // Temperature-based fan control

    // Soft start state
    static unsigned long softStartTime;
    static bool softStartActive;

    // REMOVED: coolDownStartTime, coolDownActive, wasHeating
    // REMOVED: manualHeaterPWM (replaced by mode-based logic)

    /**
     * Clamp target humidity to valid range
     */
    static float clampTargetHumidity(float humidityPct);

    /**
     * PTC control logic (mode-based)
     */
    static void updatePTCControl(SystemState& state);

    /**
     * Fan control logic (safety interlocks + PID)
     */
    static void updateFanControl(SystemState& state);
};
```

**PTC Control Logic (NEW - v2.0):**
```cpp
void ControlSystem::updatePTCControl(SystemState& state) {
    uint8_t desiredPTCPWM = 0;

    switch (state.mode) {
        case MODE_AUTO:
            // Humidity-based PID control
            if (state.featureEnabled && state.ptcEnabled) {
                if (softStartActive) {
                    // Soft start ramp
                    unsigned long elapsed = millis() - softStartTime;
                    if (elapsed >= SOFT_START_DURATION_MS) {
                        softStartActive = false;
                        float humidityError = state.targetHumidity - state.currentHumidity;
                        desiredPTCPWM = (uint8_t)ptcPID.compute(humidityError, 0);
                    } else {
                        desiredPTCPWM = (uint8_t)((elapsed * PERCENT_MAX) / SOFT_START_DURATION_MS);
                    }
                } else {
                    // Normal PID control
                    float humidityError = state.targetHumidity - state.currentHumidity;
                    desiredPTCPWM = (uint8_t)ptcPID.compute(humidityError, 0);
                }
            }
            break;

        case MODE_MANUAL:
            // ON/OFF control
            if (state.featureEnabled && state.ptcEnabled) {
                desiredPTCPWM = PERCENT_MAX;  // 100% when ON
            }
            break;

        case MODE_LOCK:
            // Always ON (controlled by PID)
            float humidityError = state.targetHumidity - state.currentHumidity;
            desiredPTCPWM = (uint8_t)ptcPID.compute(humidityError, 0);
            break;

        case MODE_READONLY:
            // Always OFF
            desiredPTCPWM = 0;
            break;

        default:
            desiredPTCPWM = 0;
            break;
    }

    state.ptcPWM = desiredPTCPWM;
}
```

**Fan Control Logic (NEW - v2.0):**
```cpp
void ControlSystem::updateFanControl(SystemState& state) {
    uint8_t desiredFanPWM = 0;

    // Safety Check 1: Temperature threshold interlock
    if (state.currentTemp > state.tempThreshold) {
        // Fan must run when temperature > threshold
        float tempError = state.currentTemp - state.tempThreshold;
        desiredFanPWM = (uint8_t)fanPID.compute(tempError, 0);
        // Apply minimum for threshold interlock
        if (desiredFanPWM < FAN_MIN_PERCENT_TEMP_THRESHOLD) {
            desiredFanPWM = FAN_MIN_PERCENT_TEMP_THRESHOLD;
        }
    }
    // Safety Check 2: PTC-Fan interlock
    else if (state.ptcPWM > 0) {
        // Fan must run when PTC is heating
        float tempError = state.currentTemp;  // Higher temp = higher fan
        desiredFanPWM = (uint8_t)fanPID.compute(tempError, 0);
        // Apply minimum for PTC interlock
        if (desiredFanPWM < FAN_MIN_PERCENT_PTC_ACTIVE) {
            desiredFanPWM = FAN_MIN_PERCENT_PTC_ACTIVE;
        }
    }
    // Normal operation: Fan off
    else {
        desiredFanPWM = 0;
    }

    state.fanPWM = desiredFanPWM;
}
```

**Acceptance Criteria:**
- [ ] SystemState is single source of truth
- [ ] No temporary variables in updatePTCControl()
- [ ] No temporary variables in updateFanControl()
- [ ] PTC control works in all modes (AUTO/MANUAL/LOCK/READONLY)
- [ ] Fan interlocks work correctly (PTC on → fan on, temp > threshold → fan on)
- [ ] Soft-start completes in 3000ms
- [ ] PID drives humidity to setpoint within ±5%RH
- [ ] Mode switching works (AUTO/MANUAL/READONLY/LOCK)
- [ ] Feature switch OFF forces READONLY mode

#### Task 3.4: Safety Guard Module
**File:** `src/SafetyGuard.h/.cpp`

**Functions:**
```cpp
class SafetyGuard {
public:
    static void init();
    static void check(SystemState& state, bool sensorOK);
    static SafetyEvent getLastEvent();
    static bool isLocked();
    static void resetLock();
    static OperatingMode getSafeMode();
    static void notifyHeatingStart(float currentTemp);
    static void notifyHeatingStop();
    static unsigned long getLockTime();
    static const char* getEventName(SafetyEvent event);
private:
    static bool locked;
    static SafetyEvent lastEvent;
    static unsigned long lockTime;
    static int sensorFailureCount;
    static int outOfRangeCount;
    static unsigned long lastRecoveryAttempt;
    static unsigned long heatingStartTime;
    static float tempAtHeatingStart;
    static OperatingMode modeBeforeLock;
    static int stableReads;

    static void triggerLock(SafetyEvent event);
};
```

**Acceptance Criteria:**
- [ ] System locks at >75°C
- [ ] System locks after 5 sensor failures
- [ ] System locks if temp outside -10°C to 85°C range
- [ ] Recovery attempts every 10 seconds
- [ ] Auto-unlock after sensor recovery

---

## 5. Phase 4: UI (Day 5)

### 5.1 Objectives
- Implement OLED display manager
- Implement input handler with mode cycling
- Create button state machine

### 5.2 Tasks

#### Task 5.1: Display Manager Module (Updated - v2.0)
**File:** `src/DisplayManager.h/.cpp`

**Functions:**
```cpp
class DisplayManager {
public:
    static void init();
    static void update(const SystemState& state);  // Read from SystemState
private:
    static void render();
    static U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2;
    static bool initialized;
    static char line1[32], line2[32], line3[32], line4[32];
};
```

**Display Layout (Updated - v2.0):**

**Normal Mode (AUTO/MANUAL/LOCK):**
```cpp
void DisplayManager::update(const SystemState& state) {
    // Line 1: Temp: XX.X°C  Hum: XX.X%
    snprintf(line1, sizeof(line1), "Temp: %.1f%cC  Hum: %.1f%%",
             state.currentTemp, (char)DEGREE_SYMBOL, state.currentHumidity);

    // Line 2: Target: XX%RH PTC: XX%
    snprintf(line2, sizeof(line2), "Target: %.0f%%RH PTC: %d%%",
             state.targetHumidity, state.ptcPWM);

    // Line 3: Fan: XX%  Thresh: XX°C
    snprintf(line3, sizeof(line3), "Fan: %d%%  Thresh: %.0f%cC",
             state.fanPWM, state.tempThreshold, (char)DEGREE_SYMBOL);

    // Line 4: WiFi: XX MQTT: XX [MODE]
    const char* modeName = getModeName(state.mode);
    snprintf(line4, sizeof(line4), "WiFi: %s MQTT: %s [%s]",
             state.wifiConnected ? "OK" : "--",
             state.mqttConnected ? "OK" : "--",
             modeName);

    render();
}
```

**READONLY Mode:**
```cpp
if (state.mode == MODE_READONLY) {
    snprintf(line2, sizeof(line2), "--- READ ONLY MODE ---");
    snprintf(line3, sizeof(line3), "Feature: %s",
             state.featureEnabled ? "ON" : "OFF");
    // Line 4: WiFi: XX MQTT: XX [READ]
    const char* modeName = getModeName(state.mode);
    snprintf(line4, sizeof(line4), "WiFi: %s MQTT: %s [%s]",
             state.wifiConnected ? "OK" : "--",
             state.mqttConnected ? "OK" : "--",
             modeName);
}
```

**Acceptance Criteria:**
- [ ] All 4 lines display correctly
- [ ] Values update in real-time
- [ ] Refresh rate is 2 Hz (500ms)
- [ ] READONLY mode shows "--- READ ONLY MODE ---"
- [ ] READONLY mode shows feature switch state

#### Task 5.2: Input Handler Module (Updated - v2.0)
**File:** `src/InputHandler.h/.cpp`

**Functions:**
```cpp
class InputHandler {
public:
    static void init();
    static InputEvent getEvent();
    static void clearEvent();
private:
    static InputEvent lastEvent;
};
```

**Button Logic (Updated - v2.0):**
- UP button: Increment target humidity by 5%RH (capped at 70%RH) - ignored in LOCK/READONLY modes
- DOWN button: Decrement target humidity by 5%RH (capped at 30%RH) - ignored in LOCK/READONLY modes
- MODE button short press: Cycle modes (AUTO → MANUAL → READONLY → LOCK → AUTO)
- MODE button long press: Toggle feature switch (ON ↔ OFF)

**Acceptance Criteria:**
- [ ] Buttons register press events
- [ ] Debounce prevents false triggers
- [ ] Target humidity clamps to 30-70%RH
- [ ] Mode cycles correctly
- [ ] Events cleared after reading
- [ ] MODE_LONG_PRESS toggles feature switch

---

## 6. Phase 5: Network (Day 6)

### 6.1 Objectives
- Implement WiFi connection manager
- Implement MQTT client
- Implement Home Assistant auto-discovery
- Implement state synchronization

### 6.2 Tasks

#### Task 6.1: WiFi Manager
**File:** `src/NetworkManager.h/.cpp` (embedded)

**Functions:**
```cpp
class NetworkManager {
public:
    static void init();
    static void update();
    static bool isConnected();  // WiFi status
    static bool isMQTTConnected();
    static bool publishState(const SystemState& state);  // Read from SystemState
    static void processCommand(const char* payload, SystemState& state);
    static void handleSetHumidity(float humidityPct);  // NEW
    static void handlePower(bool on);
    static String getDeviceID();
private:
    static void buildStateJSON(char* buffer, size_t size, const SystemState& state);
    static void buildAttributesJSON(char* buffer, size_t size, const SystemState& state);
};
```

**MQTT Topics (Updated - v2.0):**
- State: `smart-drying/{device_id}/state`
- Command: `smart-drying/{device_id}/command`
- Attributes: `smart-drying/{device_id}/attributes`
- Availability: `smart-drying/{device_id}/availability`

**State Payload (Updated - v2.0):**
```json
{
  "temperature": 45.5,
  "humidity": 65.2,
  "target_humidity": 50.0,
  "ptc_power": 75,
  "fan_power": 80,
  "ptc_state": "ON",
  "mode": "AUTO"
}
```

**Acceptance Criteria:**
- [ ] WiFi connects automatically
- [ ] MQTT connects after WiFi
- [ ] HA discovery published on startup
- [ ] State published every 5s on change
- [ ] Heartbeat published every 60s
- [ ] Commands processed correctly

---

## 7. Phase 6: Integration (Day 7)

### 7.1 Objectives
- Create FreeRTOS tasks
- Integrate all modules
- Implement inter-module communication
- Implement input event processing
- Test complete system

### 7.2 Tasks

#### Task 7.1: Main Entry Point (Updated - v2.0)
**File:** `src/main.cpp`

**Structure:**
```cpp
// Global state (single instance)
SystemState g_systemState;

void setup() {
    Serial.begin(SERIAL_BAUD_RATE);
    log("System booting...");

    // Initialize all modules
    I2CDriver::init();
    SHT30Driver::init();
    PWMDriver::init();
    ButtonDriver::init();
    DisplayManager::init();
    ControlSystem::init();
    SafetyGuard::init();
    NetworkManager::init();

    log("System initialized");

    // Create FreeRTOS tasks
    xTaskCreate(taskControl, "Control", TASK_STACK_CONTROL, NULL,
                TASK_PRIORITY_CONTROL, NULL);
    xTaskCreate(taskNetwork, "Network", TASK_STACK_NETWORK, NULL,
                TASK_PRIORITY_NETWORK, NULL);
    xTaskCreate(taskDisplay, "Display", TASK_STACK_DISPLAY, NULL,
                TASK_PRIORITY_DISPLAY, NULL);

    log("Tasks started");
}

void loop() {
    vTaskDelete(NULL);
}

// Task Control (100ms period)
void taskControl(void* pvParameters) {
    esp_task_wdt_init(WATCHDOG_TIMEOUT_SEC, true);
    esp_task_wdt_add(NULL);

    TickType_t lastWakeTime = xTaskGetTickCount();

    for (;;) {
        // Read sensor
        bool sensorOK = SHT30Driver::readTemperatureHumidity(
            g_systemState.currentTemp,
            g_systemState.currentHumidity
        );

        // Check safety
        SafetyGuard::check(g_systemState, sensorOK);
        g_systemState.safetyLocked = SafetyGuard::isLocked();
        g_systemState.lastSafetyEvent = SafetyGuard::getLastEvent();

        if (SafetyGuard::isLocked()) {
            ControlSystem::enablePTC(false);
            PWMDriver::setPTCPWM(0);
        }

        // Handle input
        InputEvent event = InputHandler::getEvent();
        if (event != INPUT_NONE) {
            processInputEvent(event, g_systemState);
            InputHandler::clearEvent();
        }

        // Control system update (unified state)
        ControlSystem::update(g_systemState);

        // Apply PWM
        PWMDriver::setPTCPWM(g_systemState.ptcPWM);
        PWMDriver::setFanPWM(g_systemState.fanPWM);

        // Feed watchdog
        esp_task_wdt_reset();

        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(TASK_PERIOD_CONTROL_MS));
    }
}

// Input Event Processing (Updated - v2.0)
void processInputEvent(InputEvent event, SystemState& state) {
    switch (event) {
        case INPUT_UP_PRESS:
            if (ControlSystem::isModeSafeForAdjustment()) {
                float newHumidity = state.targetHumidity + HUMIDITY_STEP_PCT;
                if (newHumidity <= HUMIDITY_MAX_PCT) {
                    state.targetHumidity = newHumidity;
                    ControlSystem::setTargetHumidity(state.targetHumidity);
                    log("Target humidity increased to %.0f%%RH", state.targetHumidity);
                }
            }
            break;

        case INPUT_DOWN_PRESS:
            if (ControlSystem::isModeSafeForAdjustment()) {
                float newHumidity = state.targetHumidity - HUMIDITY_STEP_PCT;
                if (newHumidity >= HUMIDITY_MIN_PCT) {
                    state.targetHumidity = newHumidity;
                    ControlSystem::setTargetHumidity(state.targetHumidity);
                    log("Target humidity decreased to %.0f%%RH", state.targetHumidity);
                }
            }
            break;

        case INPUT_MODE_PRESS:
            // Mode cycling logic
            break;

        case INPUT_MODE_LONG_PRESS:
            // Feature toggle logic
            break;

        default:
            break;
    }
}

// Task Network (asynchronous)
void taskNetwork(void* pvParameters) {
    esp_task_wdt_init(WATCHDOG_TIMEOUT_SEC, true);
    esp_task_wdt_add(NULL);

    for (;;) {
        NetworkManager::update();
        g_systemState.wifiConnected = NetworkManager::isConnected();
        g_systemState.mqttConnected = NetworkManager::isMQTTConnected();

        // Publish state if changed
        static unsigned long lastPublish = 0;
        if (millis() - lastPublish >= TASK_PERIOD_REPORT_MS) {
            NetworkManager::publishState(g_systemState);
            lastPublish = millis();
        }

        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

// Task Display (500ms period)
void taskDisplay(void* pvParameters) {
    esp_task_wdt_init(WATCHDOG_TIMEOUT_SEC, true);
    esp_task_wdt_add(NULL);

    TickType_t lastWakeTime = xTaskGetTickCount();

    for (;;) {
        // Read from unified SystemState
        DisplayManager::update(g_systemState);

        esp_task_wdt_reset();
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(TASK_PERIOD_DISPLAY_MS));
    }
}
```

**Acceptance Criteria:**
- [ ] All FreeRTOS tasks create successfully
- [ ] Task_Control runs at 100ms interval
- [ ] Task_Network runs asynchronously
- [ ] Task_Display runs at 500ms interval
- [ ] No task starvation
- [ ] System boots and reaches steady state
- [ ] All three tasks feed watchdog
- [ ] SystemState is single source of truth
- [ ] No temporary state variables

---

## 8. Phase 7: Refactoring (Day 8)

### 8.1 Objectives
- Remove redundant logic
- Delete unnecessary files
- Simplify code structure
- Consolidate state management

### 8.2 Tasks

#### Task 8.1: Remove Cooldown Logic (Completed - v2.0)
**Files Affected:**
- `src/ControlSystem.h` - Remove coolDownStartTime, coolDownActive, wasHeating
- `src/ControlSystem.cpp` - Remove cooldown state machine
- `src/config.h` - Remove FAN_COOLDOWN_DURATION_MS, FAN_COOLDOWN_PWM_PERCENT

**Acceptance Criteria:**
- [ ] Cooldown variables removed from ControlSystem
- [ ] Cooldown logic removed from update()
- [ ] Cooldown constants removed from config.h
- [ ] Fan control uses temperature threshold instead

#### Task 8.2: Remove Temperature-Based PTC Control (Completed - v2.0)
**Files Affected:**
- `src/ControlSystem.cpp` - Remove targetTemp, temperature-based PID
- `src/config.h` - Remove TEMP_MIN_C, TEMP_MAX_C, TEMP_DEFAULT_C, TEMP_STEP_C

**Acceptance Criteria:**
- [ ] Temperature-based PTC control removed
- [ ] Humidity-based PTC control implemented
- [ ] Target temperature variables removed
- [ ] Target humidity variables added

#### Task 8.3: Delete Redundant Files (See REFACTOR_PLAN.md)
**Files to Delete:**
- Old analysis files (if any)
- Backup files (if any)
- Unused documentation (if any)

**Acceptance Criteria:**
- [ ] Redundant files deleted
- [ ] Core functionality retained
- [ ] No compilation errors

---

## 9. Phase 8: Testing (Day 9)

### 9.1 Objectives
- Run comprehensive system tests
- Validate safety mechanisms
- Performance benchmarking
- Bug fixing

### 9.2 Test Plan

#### Test 9.1: Functional Tests (Updated - v2.0)

| Test Case | Steps | Expected Result |
|-----------|-------|-----------------|
| TC-001: Humidity Control | Set target to 50%RH, wait 10 minutes | Humidity reaches 50%RH ±5% |
| TC-002: Button UP | Press UP 3 times | Target humidity +15%RH |
| TC-003: Button DOWN | Press DOWN 2 times | Target humidity -10%RH |
| TC-004: Mode Switch | Press MODE 4 times | AUTO → MANUAL → READONLY → LOCK |
| TC-005: AUTO Mode PTC | Set target 60%RH, current 70%RH | PTC turns on |
| TC-006: AUTO Mode PTC | Set target 50%RH, current 45%RH | PTC turns off |
| TC-007: MANUAL Mode PTC | Switch to MANUAL, PTC ON | PTC at 100% PWM |
| TC-008: MANUAL Mode PTC | Switch to MANUAL, PTC OFF | PTC at 0% PWM |
| TC-009: LOCK Mode PTC | Switch to LOCK mode | PTC stays ON |
| TC-010: READONLY Mode PTC | Switch to READONLY mode | PTC turns off |
| TC-011: Fan Interlock PTC | PTC turns on, fan off | Fan forced to ≥70% |
| TC-012: Fan Interlock Temp | Temp rises to 65°C (threshold 60°C) | Fan forced to ≥50% |
| TC-013: Fan Turn Off | PTC off, temp 50°C | Fan turns off |
| TC-014: WiFi Reconnect | Disable WiFi, wait, re-enable | Auto-reconnects within 30s |
| TC-015: MQTT State Change | Change target humidity via MQTT | System responds within 1s |
| TC-016: HA Discovery | Check HA logs | Device discovered automatically |

#### Test 9.2: Safety Tests

| Test Case | Steps | Expected Result |
|-----------|-------|-----------------|
| TC-101: Overtemp | Heat to >75°C | PTC stops, system locks, mode=LOCK |
| TC-102: Sensor Failure | Disconnect SHT30 | PTC stops after 5 reads, retry every 10s |
| TC-103: Temp Out of Range | Simulate temp = -20°C | PTC stops after 2 reads |
| TC-104: Fan Failure Override | Force fan to 0% while PTC on | System error, PTC disabled |
| TC-105: Sensor Recovery | Reconnect SHT30 after failure | Auto-unlock after 10 good reads |

#### Test 9.3: Performance Tests

| Metric | Test Method | Target |
|--------|-------------|--------|
| Humidity Control Accuracy | Measure steady-state error | ±5%RH |
| Temperature Control Accuracy | Measure steady-state error | ±1°C |
| Sensor Latency | Time from read to result | <50ms |
| Button Response | Time from press to action | <200ms |
| Display Refresh | Measure frame rate | 2 Hz |
| Network Reconnect | Measure WiFi reconnect interval | 10 seconds |
| Task Deadlines | Monitor with FreeRTOS stats | No missed deadlines |
| Watchdog Reset | Block task, verify reset | System resets within 5s |
| CPU Usage | Measure CPU utilization | <3% |
| Control Loop Jitter | Measure loop timing variance | <5ms |

### 9.3 Test Execution

**Tools:**
- PlatformIO Unit Testing Framework
- Serial Monitor (115200 baud)
- MQTT Explorer (for MQTT debugging)
- Home Assistant Developer Tools
- Oscilloscope/Multimeter (for PWM verification)

**Test Results Documentation:**
Create `TEST_RESULTS.md` with:
- Test execution date
- Each test case result (PASS/FAIL)
- Failure root cause analysis
- Bug fixes applied

---

## 10. Phase 9: Documentation (Day 10)

### 10.1 Objectives
- Create user guide
- Create API documentation
- Finalize project documentation
- Prepare release

### 10.2 Tasks

#### Task 10.1: User Guide
**File:** `USER_GUIDE.md`

**Content:**
- Hardware assembly instructions
- Software installation (PlatformIO)
- WiFi/MQTT configuration
- Home Assistant setup
- Button operations (UPDATED - humidity adjustment)
- OLED display reference (UPDATED - shows humidity)
- Troubleshooting guide

#### Task 10.2: README.md
**File:** `README.md`

**Content:**
- Project overview
- Features (UPDATED - humidity-based control)
- Hardware requirements
- Software requirements
- Quick start guide
- File structure
- Configuration options
- License

#### Task 10.3: API Documentation
**File:** `API.md`

**Content:**
- Module API reference (UPDATED - SystemState)
- MQTT topic specification (UPDATED - target_humidity)
- JSON payload formats (UPDATED)
- Extension points for future features

#### Task 10.4: Release Notes
**File:** `RELEASE_NOTES.md`

**Content:**
- Version 2.0 features (NEW - humidity-based control)
- Breaking changes from v1.6
- Known limitations
- Future roadmap
- Credits

---

## 11. Control System Architecture (Updated - v2.0)

### 11.1 Unified State Structure

```cpp
struct SystemState {
    // Sensor readings (from SHT30)
    float currentTemp;        // Current temperature (°C)
    float currentHumidity;    // Current humidity (%RH)

    // Control targets (user-adjustable)
    float targetHumidity;     // Target humidity threshold (%RH) - NEW
    float tempThreshold;      // Fan temperature threshold (°C) - NEW

    // PTC heater state
    OperatingMode mode;       // Operating mode (AUTO/MANUAL/LOCK/READONLY)
    uint8_t ptcPWM;          // PTC heater PWM (0-100)
    bool ptcEnabled;         // PTC heater enabled flag

    // Fan state
    uint8_t fanPWM;          // Fan PWM (0-100)

    // Feature switch
    bool featureEnabled;     // Feature switch state

    // Safety state
    SafetyEvent lastSafetyEvent;  // Last safety event
    bool safetyLocked;       // Safety lock active flag

    // Network state
    bool wifiConnected;      // WiFi connection status
    bool mqttConnected;     // MQTT connection status
};
```

### 11.2 Control Flow Diagram (Updated - v2.0)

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
                │  Apply PWM Outputs   │
                │  (PTC, Fan)         │
                └──────────────────────┘
                           │
                           ▼
                ┌──────────────────────┐
                │  Process Inputs     │
                │  (Buttons)          │
                └──────────────────────┘
```

---

## 12. Pseudocode: Control Logic (Updated - v2.0)

### 12.1 PTC Control Pseudocode

```python
function updatePTCControl(state):
    desiredPTCPWM = 0

    switch state.mode:
        case MODE_AUTO:
            if state.featureEnabled AND state.ptcEnabled:
                if softStartActive:
                    elapsed = currentTime - softStartTime
                    if elapsed >= SOFT_START_DURATION_MS:
                        softStartActive = false
                        humidityError = state.targetHumidity - state.currentHumidity
                        desiredPTCPWM = ptcPID.compute(humidityError, 0)
                    else:
                        desiredPTCPWM = (elapsed * 100) / SOFT_START_DURATION_MS
                else:
                    humidityError = state.targetHumidity - state.currentHumidity
                    desiredPTCPWM = ptcPID.compute(humidityError, 0)

        case MODE_MANUAL:
            if state.featureEnabled AND state.ptcEnabled:
                desiredPTCPWM = 100  # Full power when ON

        case MODE_LOCK:
            # Always ON (controlled by PID)
            humidityError = state.targetHumidity - state.currentHumidity
            desiredPTCPWM = ptcPID.compute(humidityError, 0)

        case MODE_READONLY:
            # Always OFF
            desiredPTCPWM = 0

    state.ptcPWM = desiredPTCPWM
```

### 12.2 Fan Control Pseudocode

```python
function updateFanControl(state):
    desiredFanPWM = 0

    # Safety Check 1: Temperature threshold interlock
    if state.currentTemp > state.tempThreshold:
        tempError = state.currentTemp - state.tempThreshold
        desiredFanPWM = fanPID.compute(tempError, 0)
        # Apply minimum for threshold interlock
        if desiredFanPWM < FAN_MIN_PERCENT_TEMP_THRESHOLD:
            desiredFanPWM = FAN_MIN_PERCENT_TEMP_THRESHOLD

    # Safety Check 2: PTC-Fan interlock
    elif state.ptcPWM > 0:
        tempError = state.currentTemp  # Higher temp = higher fan
        desiredFanPWM = fanPID.compute(tempError, 0)
        # Apply minimum for PTC interlock
        if desiredFanPWM < FAN_MIN_PERCENT_PTC_ACTIVE:
            desiredFanPWM = FAN_MIN_PERCENT_PTC_ACTIVE

    # Normal operation: Fan off
    else:
        desiredFanPWM = 0

    state.fanPWM = desiredFanPWM
```

---

## 13. Success Criteria (Updated - v2.0)

### 13.1 Functional Success
- [ ] All features from REQUIREMENTS.md v2.0 implemented
- [ ] Humidity-based PTC control working
- [ ] Temperature-based fan control working
- [ ] All safety mechanisms verified
- [ ] SystemState is single source of truth
- [ ] No temporary state variables
- [ ] All mode switching logic correct

### 13.2 Quality Success
- [ ] Zero compiler warnings (treat warnings as errors)
- [ ] Code coverage >80% for critical modules
- [ ] No memory leaks (verified with heap monitor)
- [ ] All magic numbers eliminated
- [ ] All constants defined in config.h

### 13.3 Documentation Success
- [ ] User guide complete
- [ ] API documentation accurate
- [ ] Code well-commented
- [ ] README provides clear setup instructions
- [ ] REFACTOR_PLAN.md complete

---

## 14. Handoff Criteria

When ready for Developer phase:
1. All documents (REQUIREMENTS.md, PLAN.md, REFACTOR_PLAN.md) approved by Linus Reviewer
2. PlatformIO environment builds successfully
3. All module interfaces defined in header files
4. Test plan documented
5. No open questions or ambiguities
6. All Linus Reviewer issues resolved

---

**Document Version:** 2.0
**Last Updated:** 2026-03-16
**Status:** Major Redesign - Humidity-Based Control
**Changes from v1.6:**
- **Phase 3: Core Logic (Updated)**:
  - 添加 Task 3.2: 统一 SystemState 结构
  - 更新 Task 3.3: Control System 模块（湿度基础控制）
  - 更新 Task 3.4: Safety Guard 模块（保持不变）
- **Phase 4: UI (Updated)**:
  - 更新 Task 5.1: Display Manager（显示目标湿度）
  - 更新 Task 5.2: Input Handler（调整目标湿度）
- **Phase 5: Network (Updated)**:
  - 更新 Task 6.1: WiFi Manager（目标湿度 MQTT）
  - 更新状态负载（target_humidity 替代 target_temperature）
- **Phase 6: Integration (Updated)**:
  - 更新 Task 7.1: Main Entry Point（SystemState 统一管理）
  - 更新 processInputEvent（调整目标湿度）
- **Phase 7: Refactoring (NEW)**:
  - 添加 Task 8.1: 删除 Cooldown 逻辑
  - 添加 Task 8.2: 删除温度基础 PTC 控制
  - 添加 Task 8.3: 删除冗余文件
- **Section 11: Control System Architecture (NEW)**:
  - 添加 SystemState 结构定义
  - 添加控制流程图（更新）
- **Section 12: Pseudocode (NEW)**:
  - 添加 PTC 控制伪代码（湿度基础）
  - 添加风扇控制伪代码（温度阈值）
- **更新所有接受标准**

**相关文档：**
- [REQUIREMENTS.md](REQUIREMENTS.md) - 功能需求文档（已更新至 v2.0）
- [REFACTOR_PLAN.md](REFACTOR_PLAN.md) - 重构计划（待创建）
