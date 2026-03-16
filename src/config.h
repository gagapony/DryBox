#ifndef CONFIG_H
#define CONFIG_H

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

// Target temperature range (NEW - v2.2)
#define TEMP_TARGET_MIN_C      30.0f  // 30°C minimum target
#define TEMP_TARGET_MAX_C      50.0f  // 50°C maximum target
#define TEMP_TARGET_DEFAULT_C  40.0f  // 40°C default target

// Fan temperature threshold (NEW - v2.0)
#define TEMP_THRESHOLD_C       60.0f  // Fan runs when >60°C

// Safety thresholds (CRITICAL: >75°C triggers lock)
#define TEMP_CRITICAL_C        75.0f
#define TEMP_CRITICAL_MARGIN_C  0.1f  // Hysteresis margin

// Valid sensor reading range (hardware capability)
#define TEMP_VALID_MIN_C      -10.0f
#define TEMP_VALID_MAX_C       85.0f
#define TEMP_VALID_HUMIDITY_MIN_PCT  0.0f
#define TEMP_VALID_HUMIDITY_MAX_PCT  100.0f

// ============================================================================
// PID CONSTANTS (PTC - Humidity Control - NEW - v2.0)
// ============================================================================

#define PTC_PID_KP             1.0f   // Proportional gain for PTC
#define PTC_PID_KI             0.1f   // Integral gain for PTC
#define PTC_PID_KD             0.0f   // Derivative gain for PTC (optional)
#define PTC_PID_OUTPUT_MIN     0
#define PTC_PID_OUTPUT_MAX     100
#define PTC_PID_MIN_TIME_DELTA 0.001f // Minimum time delta for PID computation (seconds)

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
#define TEMP_RISE_TEST_DURATION_MS    180000  // 3 minutes
#define TEMP_RISE_MIN_C               1.0f
#define SENSOR_OUT_OF_RANGE_THRESHOLD 2  // Consecutive out-of-range reads
#define STABLE_READS_THRESHOLD        10  // FIX: Increased from 3 to 10 (1 second at 100ms period)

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
#define JSON_BUFFER_SIZE_ATTRIBUTES  512   // FIX: Increased from 256 to 512 for safety margin
#define JSON_BUFFER_SIZE_COMMAND     512   // FIX: Increased from 256 to 512 for safety margin
#define JSON_BUFFER_SIZE_DISCOVERY   1024
#define JSON_BUFFER_SIZE_CMD         128   // Topic buffer size

// ============================================================================
// PERCENTAGE CONSTANTS
// ============================================================================

#define PERCENT_MAX                  100  // Maximum percentage value

// ============================================================================
// TIME CONVERSION CONSTANTS
// ============================================================================

#define MS_TO_SEC                    1000.0f  // Milliseconds to seconds conversion

// ============================================================================
// FLOAT PRECISION CONSTANTS
// ============================================================================

#define JSON_FLOAT_SCALE             10.0f   // Scale factor for JSON float precision
#define JSON_FLOAT_DIVISOR           10.0f   // Divisor for JSON float precision

// ============================================================================
// STATE CHANGE THRESHOLDS
// ============================================================================

#define STATE_CHANGE_TEMP_THRESHOLD  0.5f    // Temperature change threshold for state change (°C)
#define STATE_CHANGE_HUMIDITY_THRESHOLD 1.0f  // Humidity change threshold for state change (%)

// ============================================================================
// SERIAL COMMUNICATION CONSTANTS
// ============================================================================

#define SERIAL_BAUD_RATE             115200  // Serial baud rate

// ============================================================================
// DELAY CONSTANTS
// ============================================================================

#define DELAY_100_MS                 100     // 100 millisecond delay
#define DELAY_1000_MS                1000    // 1000 millisecond delay

// ============================================================================
// OPERATING MODES CONSTANTS
// ============================================================================

#define NUM_MODES                    3       // Number of operating modes (v2.2: LOCK removed)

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
#define DEGREE_SYMBOL                247     // Degree symbol character code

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

// Button indices for state arrays
enum ButtonIndex {
    BTN_IDX_UP = 0,
    BTN_IDX_DOWN = 1,
    BTN_IDX_MODE = 2
};

// ============================================================================
// LOGGING SETTINGS
// ============================================================================

#define LOG_TIME_STR_SIZE           9   // "HH:MM:SS" + null terminator
#define LOG_MESSAGE_MAX_LEN         256

// ============================================================================
// DEVICE ID SETTINGS
// ============================================================================

#define DEVICE_ID_MAX_LEN           24   // MAC address format "AA:BB:CC:DD:EE:FF"

// ============================================================================
// OPERATING MODES
// ============================================================================

enum OperatingMode {
    MODE_AUTO = 0,
    MODE_MANUAL = 1,
    MODE_READONLY = 2
};

// Mode names for display/MQTT
#define MODE_NAME_AUTO              "AUTO"
#define MODE_NAME_MANUAL            "MANUAL"
#define MODE_NAME_READONLY          "READ"

// Feature toggle names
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

#endif // CONFIG_H
