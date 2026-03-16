#ifndef PWMDRIVER_H
#define PWMDRIVER_H

#include <Arduino.h>
#include "config.h"

class PWMDriver {
public:
    /**
     * Initialize PWM channels for heater and fan
     */
    static void init();

    /**
     * Set heater PWM percentage (0-100)
     * @param percent PWM duty cycle (0-100)
     */
    static void setHeaterPWM(uint8_t percent);

    /**
     * Set fan PWM percentage (0-100)
     * @param percent PWM duty cycle (0-100)
     */
    static void setFanPWM(uint8_t percent);

    /**
     * Get current heater PWM percentage
     * @return Current heater PWM (0-100)
     */
    static uint8_t getHeaterPWM();

    /**
     * Get current fan PWM percentage
     * @return Current fan PWM (0-100)
     */
    static uint8_t getFanPWM();

private:
    static uint8_t heaterPWM;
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
