/**
 * @file main.cpp
 * @brief Main application entry point with FreeRTOS tasks
 * @date 2026-03-16
 * @version 3.2 - Simplified: Unified lock scope, UP/DOWN temp in MANUAL only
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
// INPUT EVENT PROCESSING (REMOVED - v3.2)
// ============================================================================

// REMOVED: processInputEvent() - now handled by InputHandler::processEvent()
// Simplified: UP/DOWN adjust temperature only in MANUAL mode

// ============================================================================
// FREE RTOS TASKS
// ============================================================================

/**
 * @brief Control task - runs every 100ms (UPDATED - v3.3)
 */
void taskControl(void* pvParameters) {
    // Initialize watchdog for this task
    esp_task_wdt_add(NULL);

    TickType_t lastWakeTime = xTaskGetTickCount();

    log("Task Control started");

    for (;;) {
        // === Get state with lock (start of critical section) ===
        SystemState state = ControlSystem::getState();
        // === Unlock (end of critical section) ===

        // Read sensor directly into state (no temp/humidity temporary variables)
        bool sensorOK = SHT30Driver::readTemperatureHumidity(state.currentTemp, state.currentHumidity);

        // Handle input (simplified - v3.2)
        InputEvent inputEvent = InputHandler::getEvent();
        if (inputEvent != INPUT_NONE) {
            InputHandler::processEvent(inputEvent);
            InputHandler::clearEvent();
        }

        // Run control cycle (uses state reference, no internal locking)
        ControlSystem::runControlCycle(state);

        // === Set state with lock (start of critical section) ===
        ControlSystem::setState(state);
        // === Unlock (end of critical section) ===

        // Feed watchdog
        esp_task_wdt_reset();

        // Wait for next period
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(TASK_PERIOD_CONTROL_MS));
    }
}

/**
 * @brief Network task - runs asynchronously (UPDATED - v2.1)
 */
void taskNetwork(void* pvParameters) {
    // Initialize watchdog for this task
    esp_task_wdt_add(NULL);

    TickType_t lastWakeTime = xTaskGetTickCount();
    log("Task Network started");

    static unsigned long lastStatePublish = 0;

    for (;;) {
        // 1. Update network manager
        NetworkManager::update();

        // 2. Get network state
        bool wifiConnected = NetworkManager::isConnected();
        bool mqttConnected = NetworkManager::isMQTTConnected();

        // 3. Update network state atomically
        ControlSystem::updateNetworkState(wifiConnected, mqttConnected);

        // 4. Publish state if needed
        unsigned long now = millis();
        if (now - lastStatePublish >= TASK_PERIOD_REPORT_MS) {
            // Get safe copy
            SystemState state = ControlSystem::getState();
            NetworkManager::publishState(state);
            lastStatePublish = now;
        }

        // 5. Feed watchdog
        esp_task_wdt_reset();

        // 6. Small delay to prevent CPU hogging
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(TASK_PERIOD_NETWORK_MS));
    }
}

/**
 * @brief Display task - runs every 500ms (UPDATED - v2.1)
 */
void taskDisplay(void* pvParameters) {
    // Initialize watchdog for this task
    esp_task_wdt_add(NULL);

    TickType_t lastWakeTime = xTaskGetTickCount();

    log("Task Display started");

    for (;;) {
        // 1. Get safe snapshot
        SystemState state = ControlSystem::getState();

        // 2. Get mode name (v2.2: LOCK removed)
        const char* modeName;
        switch (state.mode) {
            case MODE_AUTO:
                modeName = MODE_NAME_AUTO;
                break;
            case MODE_MANUAL:
                modeName = MODE_NAME_MANUAL;
                break;
            case MODE_READONLY:
                modeName = MODE_NAME_READONLY;
                break;
            default:
                modeName = "UNKNOWN";
        }

        // 3. Update display (using snapshot)
        DisplayManager::update(state, modeName);

        // 4. Feed watchdog
        esp_task_wdt_reset();

        // 5. Wait for next period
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
    log("Version: 3.2 - Simplified Control");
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
