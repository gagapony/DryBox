/**
 * @file SHT30Driver.cpp
 * @brief SHT30 temperature and humidity sensor driver
 * @date 2026-03-12
 */

#include "SHT30Driver.h"
#include <Adafruit_SHT31.h>
#include "I2CDriver.h"
#include <time.h>
#include <sys/time.h>

static Adafruit_SHT31 sht31 = Adafruit_SHT31(&Wire);

bool SHT30Driver::initialized = false;

/**
 * @brief Initialize SHT30 sensor
 */
void SHT30Driver::init() {
    if (!initialized) {
        if (sht31.begin(SHT30_ADDR)) {
            initialized = true;
        }
    }
}

/**
 * @brief Reinitialize SHT30 sensor for recovery
 */
void SHT30Driver::reinit() {
    initialized = false;
    init();
}

/**
 * @brief Read temperature and humidity
 */
bool SHT30Driver::readTemperatureHumidity(float& tempC, float& humidity) {
    if (!initialized) {
        return false;
    }

    tempC = sht31.readTemperature();
    humidity = sht31.readHumidity();

    // Check for NaN values (indicates read failure)
    if (isnan(tempC) || isnan(humidity)) {
        return false;
    }

    return true;
}

/**
 * @brief Check if sensor is connected
 */
bool SHT30Driver::isConnected() {
    return initialized;
}
