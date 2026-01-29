//
// Created by 潘兴亚 on 2025/12/27.
//

#ifndef SERVOHUB_H
#define SERVOHUB_H

#include <Wire.h>
#ifdef ESP32
#include <arduino.h>
#endif
#include <Adafruit_PWMServoDriver.h>
#define STEPS 10

class ServoHub {
private:
    Adafruit_PWMServoDriver pwm;
    uint8_t address;
    uint16_t servoMin;  // Minimum pulse length count (500µs / 20ms = 0.05 * 4096 = 205)
    uint16_t servoMax;  // Maximum pulse length count (2500µs / 20ms = 0.25 * 4096 = 1024)
    uint16_t freq;      // Current PWM frequency
    uint16_t currentAngles[16];  // Track current angles for each channel
    uint16_t targetAngles[16];   // Target angles for smooth movement
    float servoSpeeds[16];       // Speed values for each servo
    bool servoRunning[16];       // Whether each servo is actively moving
    float stepSizes[16];         // Step sizes for smooth movement
    int remainingSteps[16];      // Remaining steps for smooth movement
    uint8_t minAngle[16];        // Minimum angle for each servo (0-180)
    uint8_t maxAngle[16];        // Maximum angle for each servo (0-180)
    bool angleLimitsEnabled[16]; // Whether angle limits are enabled for each servo

public:
    // Constructor with default address 0x40
    ServoHub(uint8_t addr = 0x40);
    
    // Initialize the PCA9685
    void begin();
    
    // Get current PWM frequency
    uint16_t getPWMFreq() { return freq; }
    
    // Set PWM frequency for servos (typically 50Hz)
    void setPWMFreq(uint16_t freq);
    
    // Set servo angle (0-180 degrees)
    void setServoAngle(uint8_t channel, uint8_t angle);
    
    // Set servo angle with custom min/max pulse width
    void setServoAngle(uint8_t channel, uint8_t angle, uint16_t minPulse, uint16_t maxPulse);
    
    // Set raw PWM value (0-4095)
    void setPWM(uint8_t channel, uint16_t on, uint16_t off);
    
    // Set pulse width in microseconds
    void setServoPulse(uint8_t channel, double pulse);
    
    // Reset all channels
    void reset();
    
    // Set servo range for calibration (min and max pulse width in microseconds)
    void setServoRange(uint16_t minVal, uint16_t maxVal);
    
    // Get servo pulse for a specific angle
    uint16_t getPulseForAngle(uint8_t angle);

    // Additional methods required for WebController
    void stopServo(uint8_t channel);
    void setServoSpeed(uint8_t channel, int8_t speed);
    void stopAllServos();
    void updateServoPositions();
    bool isAttached(uint8_t channel);
    uint16_t getCurrentAngle(uint8_t channel);
    
    // New methods for angle limits
    void setAngleLimits(uint8_t channel, uint8_t min, uint8_t max);
    void enableAngleLimits(uint8_t channel, bool enable);
    bool isAngleLimitEnabled(uint8_t channel);
    void getAngleLimits(uint8_t channel, uint8_t &min, uint8_t &max);
};

#endif //SERVOHUB_H