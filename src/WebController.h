#ifndef WEB_CONTROL_H
#define WEB_CONTROL_H

#include "ControlInterface.h"
#include <Arduino.h>
#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include "../src/ServoHub.h"  // 包含ServoHub的实现
#define DEAD_ZONE 10

class ServoHub; // 前向声明

class WebControl : public ControlInterface {
private:
    AsyncWebServer* server;
    ServoHub* servoHub;

    // 舵机控制状态
    struct ServoControlState {
        bool active;
        int speedX;  // X轴速度 (-100 to 100)
        int speedY;  // Y轴速度 (-100 to 100)
    };

    ServoControlState servoStates[4];  // 假设有4个舵机需要控制
    AsyncWebSocket *webSocket;         // WebSocket实例

    // 心跳处理相关
    unsigned long lastHeartbeat;
    unsigned long heartbeatInterval;
    int clientCount;                  // 连接的客户端数量

public:
    WebControl(ServoHub* hub);
    void begin() override;
    void processControl() override;
    void handleInput(const char* data) override;

private:
    void setupWebSocket();
    String generateWebPage();
    void handleWebSocketMessage(AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len);
    void handleHeartbeat();
};

#endif