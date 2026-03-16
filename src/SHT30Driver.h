#ifndef SHT30DRIVER_H
#define SHT30DRIVER_H

#include <Arduino.h>
#include "config.h"

class SHT30Driver {
public:
    /**
     * Initialize SHT30 sensor
     */
    static void init();

    /**
     * Read temperature and humidity from SHT30
     * @param tempC Output temperature in Celsius
     * @param humidity Output humidity in percentage (0-100)
     * @return true on success, false on failure
     */
    static bool readTemperatureHumidity(float& tempC, float& humidity);

    /**
     * Check if SHT30 sensor is connected and responding
     * @return true if connected, false otherwise
     */
    static bool isConnected();

    /**
     * Attempt to reinitialize the sensor (for recovery)
     */
    static void reinit();

private:
    static bool initialized;
};

#endif // SHT30DRIVER_H
