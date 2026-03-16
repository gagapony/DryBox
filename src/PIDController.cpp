/**
 * @file PIDController.cpp
 * @brief PID controller implementation for temperature regulation
 * @date 2026-03-12
 */

#include "PIDController.h"

/**
 * @brief Constructor
 */
PIDController::PIDController(float kp, float ki, float kd, float min, float max)
    : kp(kp), ki(ki), kd(kd), minOutput(min), maxOutput(max),
      lastInput(0.0f), integral(0.0f), lastTime(0) {
}

/**
 * @brief Compute PID output
 */
float PIDController::compute(float setpoint, float input) {
    unsigned long now = millis();
    float deltaTime = (now - lastTime) / MS_TO_SEC;  // Convert to seconds

    // Initialize on first call
    if (lastTime == 0) {
        lastTime = now;
        lastInput = input;
        return 0.0f;
    }

    // FIX: Complete division by zero protection
    // MS_TO_SEC = 1000.0f (never zero), but deltaTime can be zero if now == lastTime
    if (deltaTime <= 0.0f) {
        deltaTime = PTC_PID_MIN_TIME_DELTA;  // Use minimum time delta to avoid div/0
    }

    // Calculate error
    float error = setpoint - input;

    // Proportional term
    float P = kp * error;

    // Integral term (with anti-windup)
    integral += error * deltaTime;
    integral = clamp(integral);

    // Derivative term (on measurement to avoid derivative kick)
    // FIX: deltaTime is now guaranteed > 0.0f due to check above
    float dInput = (input - lastInput) / deltaTime;
    float D = -kd * dInput;

    // Calculate output
    float output = P + ki * integral + D;

    // Clamp output
    output = clamp(output);

    // Store state for next iteration
    lastInput = input;
    lastTime = now;

    return output;
}

/**
 * @brief Reset PID state
 */
void PIDController::reset() {
    integral = 0.0f;
    lastInput = 0.0f;
    lastTime = 0;
}

/**
 * @brief Set PID tunings
 */
void PIDController::setTunings(float kp, float ki, float kd) {
    this->kp = kp;
    this->ki = ki;
    this->kd = kd;
}

/**
 * @brief Set output limits
 */
void PIDController::setOutputLimits(float min, float max) {
    minOutput = min;
    maxOutput = max;
}

/**
 * @brief Clamp value to output range
 */
float PIDController::clamp(float value) {
    if (value > maxOutput) {
        value = maxOutput;
    } else if (value < minOutput) {
        value = minOutput;
    }
    return value;
}
