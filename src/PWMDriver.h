#ifndef PWMDRIVER_H
#define PWMDRIVER_H

#include <Arduino.h>
#include "config.h"

class PWMDriver {
public:
    /**
     * Initialize PWM channels for PTC heater and fan
     */
    static void init();

    /**
     * Set PTC heater PWM percentage (0-100) - RENAMED from setHeaterPWM
     * @param percent PWM duty cycle (0-100)
     */
    static void setPTCPWM(uint8_t percent);

    /**
     * Set fan PWM percentage (0-100)
     * @param percent PWM duty cycle (0-100)
     */
    static void setFanPWM(uint8_t percent);

    /**
     * Get current PTC heater PWM percentage - RENAMED from getHeaterPWM
     * @return Current PTC PWM (0-100)
     */
    static uint8_t getPTCPWM();

    /**
     * Get current fan PWM percentage
     * @return Current fan PWM (0-100)
     */
    static uint8_t getFanPWM();

private:
    static uint8_t ptcPWM;  // RENAMED from heaterPWM
    static uint8_t fanPWM;
    static bool initialized;

    /**
     * Convert percentage to raw PWM value
     * @param percent PWM percentage (0-100)
     * @return Raw PWM value
     */
    static uint32_t percentToRaw(uint8_t percent);
};

#endif // PWMDRIVER_H
