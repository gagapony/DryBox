/**
 * @file NetworkManager.cpp
 * @brief WiFi and MQTT communication manager for remote control and monitoring
 * @date 2026-03-16
 * @version 2.0 - Updated for humidity-based control
 */

#include "NetworkManager.h"
#include "ControlSystem.h"
#include "SafetyGuard.h"
#include <ArduinoJson.h>

// External log function (defined in main.cpp)
extern void log(const char* format, ...);

// Static member initialization
WiFiClient NetworkManager::wifiClient;
PubSubClient NetworkManager::mqttClient(wifiClient);
NetworkStatus NetworkManager::status = NET_DISCONNECTED;
unsigned long NetworkManager::lastWiFiReconnectAttempt = 0;
unsigned long NetworkManager::lastStatePublish = 0;
unsigned long NetworkManager::lastHeartbeatPublish = 0;
void (*NetworkManager::commandCallback)(const char*) = nullptr;
String NetworkManager::deviceID = "";
portMUX_TYPE NetworkManager::deviceIDMutex = portMUX_INITIALIZER_UNLOCKED;  // FIX: Mutex for thread-safe deviceID access

/**
 * @brief Initialize network manager (WiFi and MQTT)
 */
void NetworkManager::init() {
    // Generate device ID from MAC address (thread-safe)
    getDeviceID();

    // Initialize WiFi
    initWiFi();

    // Initialize MQTT
    initMQTT();
}

/**
 * @brief Update network status and maintain connections
 */
void NetworkManager::update() {
    updateWiFi();
    updateMQTT();
}

/**
 * @brief Get current network status
 */
NetworkStatus NetworkManager::getStatus() {
    return status;
}

/**
 * @brief Check if WiFi is connected
 */
bool NetworkManager::isConnected() {
    return (WiFi.status() == WL_CONNECTED);
}

/**
 * @brief Check if MQTT is connected
 */
bool NetworkManager::isMQTTConnected() {
    return mqttClient.connected();
}

/**
 * @brief Initialize WiFi connection
 */
void NetworkManager::initWiFi() {
    WiFi.mode(WIFI_STA);
    #ifdef WIFI_SSID
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    #endif
    lastWiFiReconnectAttempt = millis();
}

/**
 * @brief Update WiFi connection status
 */
void NetworkManager::updateWiFi() {
    if (WiFi.status() == WL_CONNECTED) {
        status = NET_CONNECTED;
        return;
    }

    // FIX: Use unsigned arithmetic - handles millis() overflow correctly
    unsigned long now = millis();
    if (now - lastWiFiReconnectAttempt >= WIFI_RECONNECT_INTERVAL_MS) {
        lastWiFiReconnectAttempt = now;
        WiFi.reconnect();
        status = NET_CONNECTING;
    }
}

/**
 * @brief Force WiFi reconnection
 */
bool NetworkManager::connectWiFi() {
    #ifdef WIFI_SSID
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    #endif
    return true;
}

/**
 * @brief Initialize MQTT client
 */
void NetworkManager::initMQTT() {
    #ifdef MQTT_HOST
    mqttClient.setServer(MQTT_HOST, MQTT_PORT);
    mqttClient.setCallback(mqttCallback);
    #endif
}

/**
 * @brief Update MQTT connection and loop
 */
void NetworkManager::updateMQTT() {
    if (!isConnected()) {
        return;
    }

    if (!mqttClient.connected()) {
        connectMQTT();
    }

    mqttClient.loop();

    // Heartbeat publish every 60 seconds
    // FIX: Use unsigned arithmetic - handles millis() overflow correctly
    unsigned long now = millis();
    if (now - lastHeartbeatPublish >= TASK_PERIOD_HEARTBEAT_MS) {
        lastHeartbeatPublish = now;
        publishAvailability(true);
    }
}

/**
 * @brief Connect to MQTT broker
 */
bool NetworkManager::connectMQTT() {
    #ifdef MQTT_HOST
    if (mqttClient.connect(deviceID.c_str(),
                          #ifdef MQTT_USER
                          MQTT_USER,
                          MQTT_PASS,
                          #endif
                          getAvailabilityTopic().c_str(),
                          MQTT_QOS_STATE,
                          true,
                          "offline")) {

        // Subscribe to command topic
        mqttClient.subscribe(getCommandTopic().c_str(), MQTT_QOS_COMMAND);

        // Publish discovery and initial state
        publishDiscovery();
        publishAvailability(true);

        return true;
    }
    #endif
    return false;
}

/**
 * @brief MQTT message callback
 */
void NetworkManager::mqttCallback(char* topic, byte* payload, unsigned int length) {
    // Null-terminate payload
    char message[length + 1];
    memcpy(message, payload, length);
    message[length] = '\0';

    // Process command
    processCommand(message);

    // Call user callback if set
    if (commandCallback != nullptr) {
        commandCallback(message);
    }
}

/**
 * @brief Publish current state to MQTT (UPDATED - v2.1)
 */
bool NetworkManager::publishState(const SystemState& state) {
    if (!mqttClient.connected()) {
        return false;
    }

    // Determine mode name
    const char* modeName;
    OperatingMode mode = state.mode;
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

    char buffer[JSON_BUFFER_SIZE_STATE];
    if (!buildStateJSON(buffer, sizeof(buffer), state, modeName)) {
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
 * @brief Publish availability status to MQTT
 */
bool NetworkManager::publishAvailability(bool available) {
    if (!mqttClient.connected()) {
        return false;
    }

    const char* payload = available ? "online" : "offline";
    return mqttClient.publish(getAvailabilityTopic().c_str(), payload, true);
}

/**
 * @brief Publish Home Assistant discovery config (UPDATED - v2.0)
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

/**
 * @brief Process JSON command from MQTT (UPDATED - v2.0)
 */
void NetworkManager::processCommand(const char* payload) {
    // Parse JSON command
    StaticJsonDocument<JSON_BUFFER_SIZE_COMMAND> doc;
    DeserializationError error = deserializeJson(doc, payload);

    if (error) {
        return;
    }

    // Handle power command
    if (doc.containsKey("power")) {
        const char* power = doc["power"];
        if (strcmp(power, "ON") == 0) {
            ControlSystem::enablePTC(true);  // RENAMED from enableHeater
            ControlSystem::startSoftStart();
        } else if (strcmp(power, "OFF") == 0) {
            ControlSystem::enablePTC(false);  // RENAMED from enableHeater
        }
    }

    // Handle target_humidity command (NEW - v2.0, RENAMED from target_temperature)
    if (doc.containsKey("target_humidity")) {
        float targetHumidity = doc["target_humidity"];
        if (targetHumidity >= HUMIDITY_MIN_PCT && targetHumidity <= HUMIDITY_MAX_PCT) {
            ControlSystem::setTargetHumidity(targetHumidity);  // RENAMED from setTargetTemp
        }
    }

    // Handle mode command
    if (doc.containsKey("mode")) {
        const char* mode = doc["mode"];
        if (strcmp(mode, "auto") == 0) {
            ControlSystem::setMode(MODE_AUTO);
        } else if (strcmp(mode, "manual") == 0) {
            ControlSystem::setMode(MODE_MANUAL);
        } else if (strcmp(mode, "off") == 0) {
            ControlSystem::enablePTC(false);  // RENAMED from enableHeater
        }
    }
}

/**
 * @brief Get or generate unique device ID - FIX: Thread-safe with mutex
 */
String NetworkManager::getDeviceID() {
    portENTER_CRITICAL(&deviceIDMutex);

    if (deviceID.length() == 0) {
        char deviceIDBuf[DEVICE_ID_MAX_LEN];
        String mac = WiFi.macAddress();
        // Remove colons and convert to uppercase
        int j = 0;
        for (int i = 0; i < mac.length() && j < (DEVICE_ID_MAX_LEN - 1); i++) {
            char c = mac[i];
            if (c != ':') {
                deviceIDBuf[j++] = toupper(c);
            }
        }
        deviceIDBuf[j] = '\0';
        deviceID = String(deviceIDBuf);
    }

    String result = deviceID;
    portEXIT_CRITICAL(&deviceIDMutex);

    return result;
}

/**
 * @brief Set custom command callback
 */
void NetworkManager::setCommandCallback(void (*callback)(const char*)) {
    commandCallback = callback;
}

/**
 * @brief Build state JSON payload (UPDATED - v2.1)
 * @return true if serialization successful, false if truncated
 */
bool NetworkManager::buildStateJSON(char* buffer, size_t size, const SystemState& state, const char* mode) {
    StaticJsonDocument<JSON_BUFFER_SIZE_STATE> doc;

    doc["temperature"] = round(state.currentTemp * JSON_FLOAT_SCALE) / JSON_FLOAT_DIVISOR;  // Round to 1 decimal
    doc["humidity"] = round(state.currentHumidity * JSON_FLOAT_SCALE) / JSON_FLOAT_DIVISOR;
    doc["target_humidity"] = round(state.targetHumidity * JSON_FLOAT_SCALE) / JSON_FLOAT_DIVISOR;  // v2.0
    doc["ptc_power"] = state.ptcPWM;
    doc["fan_power"] = state.fanPWM;
    doc["ptc_state"] = (state.ptcPWM > 0) ? "ON" : "OFF";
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
 * @brief Build attributes JSON payload (UPDATED - v2.0)
 * @return true if serialization successful, false if truncated
 */
bool NetworkManager::buildAttributesJSON(char* buffer, size_t size) {
    StaticJsonDocument<JSON_BUFFER_SIZE_ATTRIBUTES> doc;

    doc["device_id"] = deviceID;
    doc["uptime_seconds"] = millis() / MS_TO_SEC;
    doc["safety_locked"] = SafetyGuard::isLocked();
    doc["last_safety_event"] = SafetyGuard::getEventName(SafetyGuard::getLastEvent());
    doc["soft_start_active"] = ControlSystem::isSoftStartActive();
    // REMOVED: cooldown_active (cooldown logic removed in v2.0)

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
 * @brief Build Home Assistant discovery JSON payload (UPDATED - v2.0)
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

    // Climate entity config (UPDATED - v2.0 for humidity control)
    doc["name"] = "Smart Drying Module";
    doc["unique_id"] = "smart-drying-climate-" + deviceID;
    doc["min_temp"] = TEMP_THRESHOLD_C;  // Temperature threshold (for fan control)
    doc["max_temp"] = TEMP_CRITICAL_C;  // Critical temperature (safety limit)
    doc["min_humidity"] = HUMIDITY_MIN_PCT;  // NEW - v2.0
    doc["max_humidity"] = HUMIDITY_MAX_PCT;  // NEW - v2.0
    doc["humidity_step"] = HUMIDITY_STEP_PCT;  // NEW - v2.0

    JsonArray modes = doc.createNestedArray("modes");
    modes.add("auto");
    modes.add("manual");
    modes.add("off");

    doc["power_command_topic"] = getCommandTopic();
    doc["target_humidity_command_topic"] = getCommandTopic();  // NEW - v2.0
    doc["temperature_state_topic"] = getStateTopic();
    doc["current_humidity_topic"] = getStateTopic();  // NEW - v2.0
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

/**
 * @brief Get MQTT state topic
 */
String NetworkManager::getStateTopic() {
    return String(MQTT_BASE_TOPIC) + "/" + deviceID + "/" + MQTT_STATE_TOPIC;
}

/**
 * @brief Get MQTT command topic
 */
String NetworkManager::getCommandTopic() {
    return String(MQTT_BASE_TOPIC) + "/" + deviceID + "/" + MQTT_COMMAND_TOPIC;
}

/**
 * @brief Get MQTT attributes topic
 */
String NetworkManager::getAttributesTopic() {
    return String(MQTT_BASE_TOPIC) + "/" + deviceID + "/" + MQTT_ATTRIBUTES_TOPIC;
}

/**
 * @brief Get MQTT availability topic
 */
String NetworkManager::getAvailabilityTopic() {
    return String(MQTT_BASE_TOPIC) + "/" + deviceID + "/" + MQTT_AVAILABILITY_TOPIC;
}

/**
 * @brief Get Home Assistant discovery topic
 */
String NetworkManager::getDiscoveryTopic() {
    char topicBuffer[JSON_BUFFER_SIZE_CMD];
    snprintf(topicBuffer, sizeof(topicBuffer), HA_DISCOVERY_TOPIC_TEMPLATE, deviceID.c_str());
    return String(topicBuffer);
}
