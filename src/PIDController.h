#ifndef PIDCONTROLLER_H
#define PIDCONTROLLER_H

#include <Arduino.h>
#include "config.h"

class PIDController {
public:
    /**
     * Create PID controller with given parameters
     * @param kp Proportional gain
     * @param ki Integral gain
     * @param kd Derivative gain
     * @param min Output minimum limit
     * @param max Output maximum limit
     */
    PIDController(float kp, float ki, float kd, float min, float max);

    /**
     * Compute PID output
     * @param setpoint Target value
     * @param input Current measured value
     * @return PID output (clamped to min/max)
     */
    float compute(float setpoint, float input);

    /**
     * Reset PID controller state (clear integral, last input)
     */
    void reset();

    /**
     * Update PID tunings
     * @param kp New proportional gain
     * @param ki New integral gain
     * @param kd New derivative gain
     */
    void setTunings(float kp, float ki, float kd);

    /**
     * Set output limits
     * @param min Minimum output value
     * @param max Maximum output value
     */
    void setOutputLimits(float min, float max);

private:
    float kp, ki, kd;
    float minOutput, maxOutput;
    float lastInput;
    float integral;
    unsigned long lastTime;

    /**
     * Clamp value to limits
     * @param value Value to clamp
     * @return Clamped value
     */
    float clamp(float value);
};

#endif // PIDCONTROLLER_H
