/**
 * @file main.cpp
 * @brief Main application entry point with FreeRTOS tasks
 * @date 2026-03-16
 * @version 2.0 - Major redesign: Unified SystemState, humidity-based control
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
// GLOBAL STATE (unified, single source of truth) - UPDATED - v2.0
// ============================================================================

// REMOVED: Local SystemState struct - now use ControlSystem::getState()
// All state is now managed by ControlSystem::state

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
// INPUT EVENT PROCESSING (UPDATED - v2.0: Humidity adjustment)
// ============================================================================

/**
 * @brief Process input events from buttons
 */
void processInputEvent(InputEvent event) {
    OperatingMode currentMode = ControlSystem::getMode();

    switch (event) {
        case INPUT_UP_PRESS:
        case INPUT_DOWN_PRESS:
            // Disable humidity adjustment in LOCK and READONLY modes
            if (currentMode != MODE_LOCK && currentMode != MODE_READONLY) {
                float currentTarget = ControlSystem::getTargetHumidity();
                float newTarget = (event == INPUT_UP_PRESS) ?
                                currentTarget + HUMIDITY_STEP_PCT :
                                currentTarget - HUMIDITY_STEP_PCT;
                ControlSystem::setTargetHumidity(newTarget);
                if (event == INPUT_UP_PRESS) {
                    log("Target humidity increased to %.0f%%RH", newTarget);
                } else {
                    log("Target humidity decreased to %.0f%%RH", newTarget);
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
 * @brief Control task - runs every 100ms (UPDATED - v2.0)
 */
void taskControl(void* pvParameters) {
    // Initialize watchdog for this task
    esp_task_wdt_add(NULL);

    TickType_t lastWakeTime = xTaskGetTickCount();

    log("Task Control started");

    // REMOVED: wasHeating variable (cooldown logic removed, replaced by temperature threshold)

    // Get reference to unified SystemState
    SystemState& state = const_cast<SystemState&>(ControlSystem::getState());

    for (;;) {
        // Read sensor
        bool sensorOK = SHT30Driver::readTemperatureHumidity(
            state.currentTemp,
            state.currentHumidity
        );

        // Check safety
        SafetyGuard::check(state.currentTemp, state.currentHumidity, sensorOK);
        state.lastSafetyEvent = SafetyGuard::getLastEvent();
        state.safetyLocked = SafetyGuard::isLocked();

        if (SafetyGuard::isLocked()) {
            ControlSystem::enablePTC(false);
            PWMDriver::setPTCPWM(0);
            log("Safety lock active: %s", SafetyGuard::getEventName(state.lastSafetyEvent));
        }

        // Handle input
        InputEvent inputEvent = InputHandler::getEvent();
        if (inputEvent != INPUT_NONE) {
            processInputEvent(inputEvent);
            InputHandler::clearEvent();
        }

        // Control system update (uses unified SystemState) - UPDATED signature
        ControlSystem::update(state);

        // REMOVED: wasHeating logic and SafetyGuard::notifyHeatingStart/Stop
        // Cooldown logic removed - fan now controlled by temperature threshold

        // Feed watchdog
        esp_task_wdt_reset();

        // Wait for next period
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(TASK_PERIOD_CONTROL_MS));
    }
}

/**
 * @brief Network task - runs asynchronously (UPDATED - v2.0)
 */
void taskNetwork(void* pvParameters) {
    // Initialize watchdog for this task
    esp_task_wdt_add(NULL);

    log("Task Network started");

    // Get reference to unified SystemState
    SystemState& state = const_cast<SystemState&>(ControlSystem::getState());

    for (;;) {
        NetworkManager::update();

        // Update network state in SystemState
        state.wifiConnected = NetworkManager::isConnected();
        state.mqttConnected = NetworkManager::isMQTTConnected();

        // Publish state if changed or on heartbeat
        static unsigned long lastStatePublish = 0;
        unsigned long now = millis();

        // TODO: Update NetworkManager::publishState() to use SystemState (see NetworkManager updates below)
        // For now, publish individual values (will be refactored in next step)
        if (now - lastStatePublish >= TASK_PERIOD_REPORT_MS) {
            // Temporarily pass individual values (NetworkManager will be updated later)
            NetworkManager::publishState(
                state.currentTemp,
                state.currentHumidity,
                state.targetHumidity,  // NEW - v2.0
                state.ptcPWM,          // Renamed from heaterPWM
                state.fanPWM,
                (state.ptcPWM > 0)     // PTC state derived from PWM
            );
            lastStatePublish = now;
        }

        // Feed watchdog
        esp_task_wdt_reset();

        // Small delay to prevent CPU hogging
        vTaskDelay(pdMS_TO_TICKS(DELAY_100_MS));
    }
}

/**
 * @brief Display task - runs every 500ms (UPDATED - v2.0)
 */
void taskDisplay(void* pvParameters) {
    // Initialize watchdog for this task
    esp_task_wdt_add(NULL);

    TickType_t lastWakeTime = xTaskGetTickCount();

    log("Task Display started");

    // Get reference to unified SystemState
    SystemState& state = const_cast<SystemState&>(ControlSystem::getState());

    for (;;) {
        // Get mode name
        const char* modeName;
        switch (state.mode) {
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

        // TODO: Update DisplayManager::update() to use SystemState (see DisplayManager updates below)
        // For now, pass individual values (will be refactored in next step)
        DisplayManager::update(
            state.currentTemp,
            state.currentHumidity,
            state.targetHumidity,    // NEW - v2.0
            state.ptcPWM,            // Renamed from heaterPWM
            state.fanPWM,
            0,                       // fanRPM (not tracked in v2.0)
            state.wifiConnected,
            state.mqttConnected,
            modeName,
            state.featureEnabled,
            (state.mode == MODE_READONLY)
        );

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
    log("Version: 2.0 - Humidity-Based Control");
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

    // Initialize control system (creates SystemState)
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
