#include "ServoHub.h"

// Constructor
ServoHub::ServoHub(uint8_t addr) : pwm(addr) {
    address = addr;
    // Default values for 50Hz servo: 0.5ms to 2.5ms pulse width
    // For 50Hz: 20ms period, 4096 counts per period
    // 0.5ms = 102 counts, 2.5ms = 512 counts
    servoMin = 102;  // 0.5ms pulse
    servoMax = 512;  // 2.5ms pulse
    freq = 50;       // Default 50Hz frequency
    
    // Initialize all angles to 90 degrees (center position)
    for(int i = 0; i < 16; i++) {
        currentAngles[i] = 100;
        targetAngles[i] = 100;
        servoSpeeds[i] = 0;  // Speed in degrees per update cycle
        servoRunning[i] = false;  // Whether the servo is actively moving
        stepSizes[i] = 0;     // Step size for smooth movement
        remainingSteps[i] = 0; // Remaining steps for movement
        
        // Initialize angle limits (default: full range 0-180)
        minAngle[i] = 0;
        maxAngle[i] = 180;
        angleLimitsEnabled[i] = true; // Enable limits by default
    }
    minAngle[1] = 110;
    minAngle[2] = 90;
    minAngle[3] = 110;
}

// Initialize the PCA9685
void ServoHub::begin() {
    pwm.begin();
    pwm.setOscillatorFrequency(25000000); // Set oscillator frequency to 25MHz
    setPWMFreq(50); // Standard 50Hz for servos
}

// Set PWM frequency for servos (typically 50Hz)
void ServoHub::setPWMFreq(uint16_t freqHz) {
    pwm.setPWMFreq(freqHz);
    freq = freqHz;
}

// Set servo angle (0-180 degrees)
void ServoHub::setServoAngle(uint8_t channel, uint8_t angle) {
    if(channel >= 16) return; // Invalid channel
    
    // Apply angle limits if enabled
    if(angleLimitsEnabled[channel]) {
        angle = constrain(angle, minAngle[channel], maxAngle[channel]);
    } else {
        angle = constrain(angle, 0, 180);
    }
    
    // Map angle (0-180) to pulse length (servoMin-servoMax)
    uint16_t pulse = map(angle, 0, 180, servoMin, servoMax);
    
    // Set the PWM value
    pwm.setPWM(channel, 0, pulse);
    
    // Update stored angle
    currentAngles[channel] = angle;
    targetAngles[channel] = angle;  // Also set as target since we're setting directly
    servoRunning[channel] = false;  // Not actively moving to a target
    remainingSteps[channel] = 0;    // Clear any ongoing movement
}

// Set servo angle with custom min/max pulse width
void ServoHub::setServoAngle(uint8_t channel, uint8_t angle, uint16_t minPulse, uint16_t maxPulse) {
    if(channel >= 16) return; // Invalid channel
    
    // Apply angle limits if enabled
    if(angleLimitsEnabled[channel]) {
        angle = constrain(angle, minAngle[channel], maxAngle[channel]);
    } else {
        angle = constrain(angle, 0, 180);
    }
    
    // Map angle (0-180) to pulse length (minPulse-maxPulse)
    uint16_t pulse = map(angle, 0, 180, minPulse, maxPulse);
    
    // Set the PWM value
    pwm.setPWM(channel, 0, pulse);
    
    // Update stored angle
    currentAngles[channel] = angle;
    targetAngles[channel] = angle;  // Also set as target since we're setting directly
    servoRunning[channel] = false;  // Not actively moving to a target
    remainingSteps[channel] = 0;    // Clear any ongoing movement
}

// Set raw PWM value (0-4095)
void ServoHub::setPWM(uint8_t channel, uint16_t on, uint16_t off) {
    pwm.setPWM(channel, on, off);
}

// Set pulse width in microseconds
void ServoHub::setServoPulse(uint8_t channel, double pulse) {
    // Convert pulse in microseconds to PWM value
    // For 50Hz: 20ms period = 20000µs, 4096 counts per period
    // So 1µs = 4096/20000 = 0.2048 counts
    double pulseCount = pulse * 4096 / 20000;
    pwm.setPWM(channel, 0, (uint16_t)pulseCount);
}

// Reset all channels
void ServoHub::reset() {
    pwm.begin();
    setPWMFreq(50);
    
    // Reset all stored angles to 90 degrees
    for(int i = 0; i < 16; i++) {
        currentAngles[i] = 90;
        targetAngles[i] = 90;
        servoSpeeds[i] = 0;
        servoRunning[i] = false;
        stepSizes[i] = 0;
        remainingSteps[i] = 0;
        
        // Keep the angle limits settings
    }
}

// Set servo range for calibration (min and max pulse width in microseconds)
void ServoHub::setServoRange(uint16_t minVal, uint16_t maxVal) {
    // Convert microsecond values to PCA9685 counts
    // For 50Hz: 20ms period = 20000µs, 4096 counts per period
    // So 1µs = 4096/20000 = 0.2048 counts
    servoMin = (uint16_t)(minVal * 4096 / 20000);
    servoMax = (uint16_t)(maxVal * 4096 / 20000);
}

// Get servo pulse for a specific angle
uint16_t ServoHub::getPulseForAngle(uint8_t angle) {
    angle = constrain(angle, 0, 180);
    return map(angle, 0, 180, servoMin, servoMax);
}


// Additional methods required for WebController

// Stop servo (set to current position)
void ServoHub::stopServo(uint8_t channel) {
    if(channel >= 0 && channel < 16) {
        // Set the current position as the target to stop movement
        targetAngles[channel] = currentAngles[channel];
        servoSpeeds[channel] = 0;
        servoRunning[channel] = false;
        remainingSteps[channel] = 0;  // Stop any ongoing smooth movement
        
        // Apply angle limits to current position if necessary
        if(angleLimitsEnabled[channel]) {
            currentAngles[channel] = constrain(currentAngles[channel], minAngle[channel], maxAngle[channel]);
        }
        
        // Actually set the servo to the current position
        uint16_t pulse = map(currentAngles[channel], 0, 180, servoMin, servoMax);
        pwm.setPWM(channel, 0, pulse);
    }
}

void ServoHub::setServoSpeed(uint8_t channel, int8_t speed) {
    if(channel >= 0 && channel < 16) {
        // 保存速度值用于后续连续更新
        servoSpeeds[channel] = speed;
        // 如果是0速度，则停止运动
        if(speed == 0) {
            servoRunning[channel] = false;
        } else {
            servoRunning[channel] = true;
        }
    }
}

// Stop all servos
void ServoHub::stopAllServos() {
    for(int i = 0; i < 16; i++) {
        stopServo(i);
    }
}

void ServoHub::updateServoPositions() {
    for(int i = 0; i < 16; i++) {
        if(servoRunning[i]) {
            if(servoSpeeds[i] != 0) {
                // 根据速度更新当前位置
                int newAngle = currentAngles[i] + (servoSpeeds[i] / 10); // 适当缩放速度

                // 应用角度限制
                if(angleLimitsEnabled[i]) {
                    newAngle = constrain(newAngle, minAngle[i], maxAngle[i]);
                } else {
                    newAngle = constrain(newAngle, 0, 180);
                }

                // 检查是否达到极限，如果是则停止
                if(newAngle == currentAngles[i]) {
                    servoRunning[i] = false;
                } else {
                    currentAngles[i] = newAngle;
                    Serial.printf("currentAngles:%d\n", newAngle);
                    uint16_t pulse = map(currentAngles[i], 0, 180, servoMin, servoMax);
                    pwm.setPWM(i, 0, pulse);
                }
            }
        }
    }
}

// Check if servo is attached
bool ServoHub::isAttached(uint8_t channel) {
    // Since we're controlling PCA9685 channels directly, 
    // we consider all channels as attached if they're in valid range
    return (channel >= 0 && channel < 16);
}

// Get current angle
uint16_t ServoHub::getCurrentAngle(uint8_t channel) {
    if(channel >= 0 && channel < 16) {
        return currentAngles[channel];
    }
    return 90; // Return center position if invalid channel
}

// New methods for angle limits

// Set angle limits for a specific servo
void ServoHub::setAngleLimits(uint8_t channel, uint8_t min, uint8_t max) {
    if(channel >= 16) return; // Invalid channel
    
    // Ensure min is not greater than max
    if(min > max) return;
    
    minAngle[channel] = min;
    maxAngle[channel] = max;
    
    // Adjust current and target angles if they exceed the new limits
    if(angleLimitsEnabled[channel]) {
        currentAngles[channel] = constrain(currentAngles[channel], min, max);
        targetAngles[channel] = constrain(targetAngles[channel], min, max);
    }
}

// Enable or disable angle limits for a specific servo
void ServoHub::enableAngleLimits(uint8_t channel, bool enable) {
    if(channel >= 16) return; // Invalid channel
    
    angleLimitsEnabled[channel] = enable;
}

// Check if angle limits are enabled for a specific servo
bool ServoHub::isAngleLimitEnabled(uint8_t channel) {
    if(channel >= 16) return false; // Invalid channel
    
    return angleLimitsEnabled[channel];
}

// Get current angle limits for a specific servo
void ServoHub::getAngleLimits(uint8_t channel, uint8_t &min, uint8_t &max) {
    if(channel >= 16) {
        min = 0;
        max = 180;
        return;
    }
    
    min = minAngle[channel];
    max = maxAngle[channel];
}