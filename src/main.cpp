/**
 * @file main.cpp
 * @brief Main application entry point with FreeRTOS tasks
 * @date 2026-03-12
 */

#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_task_wdt.h"
#include "config.h"
#include "I2CDriver.h"
#include "SHT30Driver.h"
#include "PWMDriver.h"
#include "ButtonDriver.h"
#include "DisplayManager.h"
#include "ControlSystem.h"
#include "SafetyGuard.h"
#include "NetworkManager.h"
#include "InputHandler.h"

// ============================================================================
// GLOBAL STATE
// ============================================================================

struct SystemState {
    float currentTemp = 0.0f;
    float humidity = 0.0f;
    float targetTemp = TEMP_DEFAULT_C;
    uint8_t heaterPWM = 0;
    uint8_t fanPWM = 0;
    uint16_t fanRPM = 0;
    bool heaterOn = false;
    SafetyEvent safetyEvent = SAFETY_NONE;
    InputEvent inputEvent = INPUT_NONE;
} state;

// ============================================================================
// LOGGING INFRASTRUCTURE
// ============================================================================

/**
 * @brief Log function with timestamp
 */
void log(const char* format, ...) {
    char timeStr[LOG_TIME_STR_SIZE];
    struct tm timeinfo;
    getLocalTime(&timeinfo);
    strftime(timeStr, sizeof(timeStr), "%H:%M:%S", &timeinfo);

    char message[LOG_MESSAGE_MAX_LEN];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    Serial.printf("[%s] %s\n", timeStr, message);
}

// ============================================================================
// INPUT EVENT PROCESSING
// ============================================================================

/**
 * @brief Process input events from buttons
 */
void processInputEvent(InputEvent event) {
    OperatingMode currentMode = ControlSystem::getMode();

    switch (event) {
        case INPUT_UP_PRESS:
        case INPUT_DOWN_PRESS:
            // Disable temperature adjustment in LOCK and READONLY modes
            if (currentMode != MODE_LOCK && currentMode != MODE_READONLY) {
                float currentTarget = ControlSystem::getTargetTemp();
                float newTarget = (event == INPUT_UP_PRESS) ?
                                currentTarget + TEMP_STEP_C :
                                currentTarget - TEMP_STEP_C;
                ControlSystem::setTargetTemp(newTarget);
                if (event == INPUT_UP_PRESS) {
                    log("Target temp increased to %.1f°C", newTarget);
                } else {
                    log("Target temp decreased to %.1f°C", newTarget);
                }
            }
            break;

        case INPUT_MODE_PRESS:
            if (currentMode == MODE_LOCK) {
                if (!SafetyGuard::isLocked()) {
                    ControlSystem::setMode(SafetyGuard::getSafeMode());
                    log("Mode restored after lock");
                } else {
                    log("Cannot exit LOCK mode - safety event active");
                }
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

        case INPUT_UP_LONG_PRESS:
        case INPUT_DOWN_LONG_PRESS:
            // Reserved for future features
            log("Long press detected (reserved for future features)");
            break;

        case INPUT_MODE_LONG_PRESS:
            // 切换功能开关
            {
                bool current = ControlSystem::isFeatureEnabled();
                ControlSystem::setFeatureEnabled(!current);
                log("Feature toggled to %s", ControlSystem::isFeatureEnabled() ? "ON" : "OFF");
            }
            break;

        case INPUT_NONE:
        default:
            break;
    }
}

// ============================================================================
// FREE RTOS TASKS
// ============================================================================

/**
 * @brief Control task - runs every 100ms
 */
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

/**
 * @brief Network task - runs asynchronously
 */
void taskNetwork(void* pvParameters) {
    // Initialize watchdog for this task
    esp_task_wdt_add(NULL);

    log("Task Network started");

    for (;;) {
        NetworkManager::update();

        // Publish state if changed or on heartbeat
        static float lastTemp = 0.0f;
        static float lastTargetTemp = 0.0f;
        static float lastHumidity = 0.0f;
        static uint8_t lastHeaterPWM = 0;
        static uint8_t lastFanPWM = 0;
        static bool lastHeaterOn = false;

        // Initialize static variables for state tracking
        static unsigned long lastStatePublish = 0;
        unsigned long now = millis();

        bool stateChanged = (fabs(state.currentTemp - lastTemp) > STATE_CHANGE_TEMP_THRESHOLD) ||
                           (fabs(state.targetTemp - lastTargetTemp) > 0.0f) ||
                           (fabs(state.humidity - lastHumidity) > STATE_CHANGE_HUMIDITY_THRESHOLD) ||
                           (state.heaterPWM != lastHeaterPWM) ||
                           (state.fanPWM != lastFanPWM) ||
                           (state.heaterOn != lastHeaterOn);

        if (stateChanged || (now - lastStatePublish >= TASK_PERIOD_HEARTBEAT_MS)) {
            NetworkManager::publishState(state.currentTemp, state.humidity, state.targetTemp,
                                        state.heaterPWM, state.fanPWM, state.heaterOn);
            lastTemp = state.currentTemp;
            lastTargetTemp = state.targetTemp;
            lastHumidity = state.humidity;
            lastHeaterPWM = state.heaterPWM;
            lastFanPWM = state.fanPWM;
            lastHeaterOn = state.heaterOn;
            lastStatePublish = now;
        }

        // Feed watchdog
        esp_task_wdt_reset();

        // Small delay to prevent CPU hogging
        vTaskDelay(pdMS_TO_TICKS(DELAY_100_MS));
    }
}

/**
 * @brief Display task - runs every 500ms
 */
void taskDisplay(void* pvParameters) {
    // Initialize watchdog for this task
    esp_task_wdt_add(NULL);

    TickType_t lastWakeTime = xTaskGetTickCount();

    log("Task Display started");

    for (;;) {
        // Get mode name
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

        // Update display
        DisplayManager::update(state.currentTemp, state.humidity, state.targetTemp,
                              state.heaterPWM, state.fanPWM, state.fanRPM,
                              NetworkManager::isConnected(),
                              NetworkManager::isMQTTConnected(),
                              modeName,
                              ControlSystem::isFeatureEnabled(),
                              (mode == MODE_READONLY));

        // Feed watchdog
        esp_task_wdt_reset();

        // Wait for next period
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(TASK_PERIOD_DISPLAY_MS));
    }
}

// ============================================================================
// MAIN SETUP AND LOOP
// ============================================================================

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

    // Initialize I2C driver
    log("Initializing I2C...");
    I2CDriver::init();

    // Initialize sensors
    log("Initializing SHT30 sensor...");
    SHT30Driver::init();

    // Initialize PWM
    log("Initializing PWM drivers...");
    PWMDriver::init();

    // Initialize buttons
    log("Initializing button driver...");
    ButtonDriver::init();

    // Initialize input handler
    InputHandler::init();

    // Initialize display
    log("Initializing OLED display...");
    DisplayManager::init();
    DisplayManager::showMessage("System", "Initializing...");

    // Initialize control system
    log("Initializing control system...");
    ControlSystem::init();

    // Initialize safety guard
    log("Initializing safety guard...");
    SafetyGuard::init();

    // Initialize network manager
    log("Initializing network manager...");
    NetworkManager::init();

    log("========================================");
    log("All modules initialized");
    log("========================================");

    // Small delay to stabilize
    delay(DELAY_1000_MS);

    // Create FreeRTOS tasks
    log("Creating tasks...");

    xTaskCreate(taskControl, "Control", TASK_STACK_CONTROL, NULL,
                TASK_PRIORITY_CONTROL, NULL);

    xTaskCreate(taskNetwork, "Network", TASK_STACK_NETWORK, NULL,
                TASK_PRIORITY_NETWORK, NULL);

    xTaskCreate(taskDisplay, "Display", TASK_STACK_DISPLAY, NULL,
                TASK_PRIORITY_DISPLAY, NULL);

    log("========================================");
    log("All tasks started");
    log("System ready!");
    log("========================================");
}

/**
 * @brief Main loop (empty - FreeRTOS handles scheduling)
 */
void loop() {
    // Empty - FreeRTOS handles scheduling
    vTaskDelete(NULL);
}
