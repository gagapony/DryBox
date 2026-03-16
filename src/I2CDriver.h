#ifndef I2CDRIVER_H
#define I2CDRIVER_H

#include <Arduino.h>
#include <Wire.h>
#include "config.h"

class I2CDriver {
public:
    /**
     * Initialize I2C bus with defined SDA/SCL pins and frequency
     */
    static void init();

    /**
     * Write data to I2C device
     * @param addr I2C device address
     * @param data Pointer to data buffer
     * @param len Number of bytes to write
     * @return true on success, false on failure
     */
    static bool write(uint8_t addr, const uint8_t* data, size_t len);

    /**
     * Read data from I2C device
     * @param addr I2C device address
     * @param data Pointer to data buffer
     * @param len Number of bytes to read
     * @return true on success, false on failure
     */
    static bool read(uint8_t addr, uint8_t* data, size_t len);

    /**
     * Write then read from I2C device (combined transaction)
     * @param addr I2C device address
     * @param wdata Pointer to write data buffer
     * @param wlen Number of bytes to write
     * @param rdata Pointer to read data buffer
     * @param rlen Number of bytes to read
     * @return true on success, false on failure
     */
    static bool writeRead(uint8_t addr, const uint8_t* wdata, size_t wlen,
                          uint8_t* rdata, size_t rlen);
};

#endif // I2CDRIVER_H
