#ifndef NETWORKMANAGER_H
#define NETWORKMANAGER_H

#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include "config.h"

enum NetworkStatus {
    NET_DISCONNECTED = 0,
    NET_CONNECTING,
    NET_CONNECTED
};

class NetworkManager {
public:
    /**
     * Initialize network manager
     */
    static void init();

    /**
     * Update network manager (call periodically)
     */
    static void update();

    /**
     * Get network status
     * @return Current NetworkStatus
     */
    static NetworkStatus getStatus();

    /**
     * Check if WiFi is connected
     * @return true if WiFi connected
     */
    static bool isConnected();

    /**
     * Check if MQTT is connected
     * @return true if MQTT connected
     */
    static bool isMQTTConnected();

    /**
     * Publish full system state (UPDATED - v2.0)
     * @param temp Current temperature
     * @param humidity Current humidity
     * @param targetHumidity Target humidity in %RH (NEW - v2.0)
     * @param ptcPWM PTC heater PWM percentage (RENAMED from heatPWM)
     * @param fanPWM Fan PWM percentage
     * @param ptcOn PTC heater state (RENAMED from heaterOn)
     * @return true if published successfully
     */
    static bool publishState(float temp, float humidity, float targetHumidity,
                            uint8_t ptcPWM, uint8_t fanPWM, bool ptcOn);

    /**
     * Publish system attributes
     * @return true if published successfully
     */
    static bool publishAttributes();

    /**
     * Publish availability status
     * @param available true if available, false otherwise
     * @return true if published successfully
     */
    static bool publishAvailability(bool available);

    /**
     * Publish Home Assistant discovery configuration (UPDATED - v2.0)
     * @return true if published successfully
     */
    static bool publishDiscovery();

    /**
     * Process incoming MQTT command
     * @param payload Command payload (JSON string)
     */
    static void processCommand(const char* payload);

    /**
     * Get device ID (from MAC address)
     * @return Device ID string
     */
    static String getDeviceID();

    /**
     * Set command callback
     * @param callback Function to call when command received
     */
    static void setCommandCallback(void (*callback)(const char*));

private:
    static WiFiClient wifiClient;
    static PubSubClient mqttClient;
    static NetworkStatus status;
    static unsigned long lastWiFiReconnectAttempt;
    static unsigned long lastStatePublish;
    static unsigned long lastHeartbeatPublish;
    static void (*commandCallback)(const char*);
    static String deviceID;

    // WiFi Management
    static void initWiFi();
    static void updateWiFi();
    static bool connectWiFi();

    // MQTT Management
    static void initMQTT();
    static void updateMQTT();
    static bool connectMQTT();
    static void mqttCallback(char* topic, byte* payload, unsigned int length);

    // JSON Building (UPDATED - v2.0)
    static bool buildStateJSON(char* buffer, size_t size, float temp,
                              float humidity, float targetHumidity, uint8_t ptcPWM,
                              uint8_t fanPWM, bool ptcOn, const char* mode);
    static bool buildAttributesJSON(char* buffer, size_t size);
    static bool buildDiscoveryJSON(char* buffer, size_t size);

    // Topic Helpers
    static String getStateTopic();
    static String getCommandTopic();
    static String getAttributesTopic();
    static String getAvailabilityTopic();
    static String getDiscoveryTopic();
};

#endif // NETWORKMANAGER_H
