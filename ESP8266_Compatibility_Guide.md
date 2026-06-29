# ESP8266 兼容性改造指南

## 修改概述

本项目已成功改造为同时支持ESP32和ESP8266平台。主要修改包括：

## 1. platformio.ini 配置文件修改

添加了ESP8266环境配置：
```ini
; ESP8266 configuration
[env:esp8266]
platform = espressif8266
board = nodemcuv2
framework = arduino
monitor_speed = 115200

lib_deps =
    adafruit/Adafruit PWM Servo Driver Library@^2.4.0
    ottowinter/ESPAsyncTCP@^1.2.2
    ottowinter/ESPAsyncWebServer@^3.2.2
```

## 2. 头文件包含修改

### ServoHub.h
```cpp
// 修改前
#ifdef ESP32
#include <arduino.h>
#endif

// 修改后
#if defined(ESP32) || defined(ESP8266)
#include <Arduino.h>
#endif
```

### WebController.h
```cpp
// 修改前
#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>

// 修改后
#if defined(ESP32)
#include <WiFi.h>
#include <AsyncTCP.h>
#elif defined(ESP8266)
#include <ESP8266WiFi.h>
#include <ESPAsyncTCP.h>
#endif

#include <ESPAsyncWebServer.h>
```

### main.cpp
```cpp
// 修改前
#include <WiFi.h>
#include <WebServer.h>

// 修改后
#if defined(ESP32)
#include <WiFi.h>
#elif defined(ESP8266)
#include <ESP8266WiFi.h>
#endif
```

## 3. 平台特定代码修改

### ServoHub.cpp - 振荡器频率设置
```cpp
void ServoHub::begin() {
    pwm.begin();
#if defined(ESP32)
    pwm.setOscillatorFrequency(25000000); // ESP32需要设置振荡器频率
#elif defined(ESP8266)
    // ESP8266使用默认振荡器频率
#endif
    setPWMFreq(50);
}
```

### main.cpp - I2C引脚配置
```cpp
// I2C设备扫描函数
for(address = 1; address < 127; address++) {
#if defined(ESP32)
    Wire.begin(4, 5); // ESP32: SDA=GPIO4, SCL=GPIO5
#elif defined(ESP8266)
    Wire.begin(); // ESP8266: 使用默认引脚D2(GPIO4)=SDA, D1(GPIO5)=SCL
#endif
    // ... 其余代码保持不变
}

// setup函数中的I2C初始化
#if defined(ESP32)
Wire.begin(4, 5);  // ESP32: SDA=GPIO4, SCL=GPIO5
Serial.println("I2C initialized on GPIO4 (SDA) and GPIO5 (SCL)");
#elif defined(ESP8266)
Wire.begin();  // ESP8266: 使用默认引脚
Serial.println("I2C initialized on D2(SDA) and D1(SCL)");
#endif
```

## 4. 编译和上传

### 编译ESP8266版本
```bash
pio run -e esp8266
```

### 编译ESP32版本
```bash
pio run -e esp32
```

### 上传到设备
```bash
# ESP8266
pio run -e esp8266 -t upload

# ESP32
pio run -e esp32 -t upload
```

## 5. 硬件连接说明

### ESP32连接 (NodeMCU-32S)
- SDA: GPIO4 (D2)
- SCL: GPIO5 (D1)
- PCA9685 VCC: 5V
- PCA9685 GND: GND
- PCA9685 SDA: 连接到ESP32 GPIO4
- PCA9685 SCL: 连接到ESP32 GPIO5

### ESP8266连接 (NodeMCU)
- SDA: D2 (GPIO4)
- SCL: D1 (GPIO5)
- PCA9685 VCC: 5V
- PCA9685 GND: GND
- PCA9685 SDA: 连接到ESP8266 D2
- PCA9685 SCL: 连接到ESP8266 D1

## 6. 功能特性

两个平台版本具有相同的功能：
- WiFi热点模式 (SSID: ESP32-ServoHub 或 ESP8266-ServoHub)
- Web界面控制四个舵机
- WebSocket实时通信
- 串口命令控制
- 舵机速度控制和角度限制

## 7. 注意事项

1. ESP8266内存相对较小，请注意内存使用
2. 两个平台的WiFi热点名称可能需要根据实际情况调整
3. 确保供电稳定，PCA9685需要5V电源
4. I2C总线上建议添加上拉电阻(4.7kΩ)

## 8. 故障排除

如果遇到编译问题：
1. 确认PlatformIO已正确安装
2. 检查库依赖是否完整下载
3. 清理编译缓存：`pio run --target clean`
4. 重新编译：`pio run -e esp8266`

如果遇到运行问题：
1. 检查串口监视器输出
2. 确认I2C连接正确
3. 验证电源供应稳定
4. 检查WiFi连接状态