/**
 * @file I2CDriver.cpp
 * @brief I2C communication driver for sensors and display
 * @date 2026-03-12
 */

#include "I2CDriver.h"

/**
 * @brief Initialize I2C bus
 */
void I2CDriver::init() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ);
}

/**
 * @brief Write data to I2C device
 */
bool I2CDriver::write(uint8_t addr, const uint8_t* data, size_t len) {
    Wire.beginTransmission(addr);
    Wire.write(data, len);
    return (Wire.endTransmission() == 0);
}

/**
 * @brief Read data from I2C device
 */
bool I2CDriver::read(uint8_t addr, uint8_t* data, size_t len) {
    Wire.requestFrom(addr, len);
    if (Wire.available() < len) {
        return false;
    }
    for (size_t i = 0; i < len; i++) {
        data[i] = Wire.read();
    }
    return true;
}

/**
 * @brief Write then read from I2C device
 */
bool I2CDriver::writeRead(uint8_t addr, const uint8_t* wdata, size_t wlen,
                          uint8_t* rdata, size_t rlen) {
    Wire.beginTransmission(addr);
    Wire.write(wdata, wlen);
    if (Wire.endTransmission() != 0) {
        return false;
    }
    Wire.requestFrom(addr, rlen);
    if (Wire.available() < rlen) {
        return false;
    }
    for (size_t i = 0; i < rlen; i++) {
        rdata[i] = Wire.read();
    }
    return true;
}
