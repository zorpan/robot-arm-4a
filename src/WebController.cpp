#include "WebController.h"
#include "ServoHub.h"  // 包含ServoHub的实现

WebControl::WebControl(ServoHub* hub) : servoHub(hub), server(nullptr), webSocket(nullptr), 
                                       lastHeartbeat(0), heartbeatInterval(30000), clientCount(0) {  // 30秒心跳间隔
    // 初始化舵机控制状态
    for(int i = 0; i < 4; i++) {
        servoStates[i].active = false;
        servoStates[i].speedX = 0;
        servoStates[i].speedY = 0;
    }
}

void WebControl::begin() {
    server = new AsyncWebServer(80);
    webSocket = new AsyncWebSocket("/ws");

    // 设置WebSocket事件处理
    setupWebSocket();
    
    // 提供Web界面
    server->on("/", HTTP_GET, [this](AsyncWebServerRequest *request){
        request->send(200, "text/html", generateWebPage());
    });
    
    server->addHandler(webSocket);
    server->begin();
    Serial.println("Web control started on port 80");
}

void WebControl::setupWebSocket() {
    webSocket->onEvent([this](AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len){
        handleWebSocketMessage(client, type, arg, data, len);
    });
}

void WebControl::handleWebSocketMessage(AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len) {
    if(type == WS_EVT_CONNECT) {
        Serial.printf("WebSocket client #%u connected from %s\n", client->id(), client->remoteIP().toString().c_str());
        clientCount++;
        lastHeartbeat = millis();  // 更新最后心跳时间
    } else if(type == WS_EVT_DISCONNECT) {
        Serial.printf("WebSocket client #%u disconnected\n", client->id());
        clientCount--;
        if(clientCount < 0) clientCount = 0;  // 防止负数
        
        // 客户端断开连接时停止所有舵机
        for(int i = 0; i < 4; i++) {
            this->servoHub->stopServo(i*2);
            this->servoHub->stopServo(i*2+1);
            this->servoStates[i].active = false;
        }
    } else if(type == WS_EVT_DATA) {
        // 使用简化的二进制协议而非JSON
        // 数据格式: [command_byte][servo_id][data1][data2]
        if(len >= 3) {
            uint8_t command = data[0];
            uint8_t servoId = data[1];
            int8_t data1 = (int8_t)data[2];
            int8_t data2 = (len > 3) ? (int8_t)data[3] : 0;
            
            if(command == 0x01) { // JOYSTICK command
                if(servoId >= 0 && servoId < 4) {
                    // 添加死区处理，只有当摇杆偏移超过阈值时才激活

                    int adjustedData1 = abs(data1) > DEAD_ZONE ? data1 : 0;
                    int adjustedData2 = abs(data2) > DEAD_ZONE ? data2 : 0;
                    
                    servoStates[servoId].active = (abs(adjustedData1) > DEAD_ZONE || abs(adjustedData2) > DEAD_ZONE);
                    servoStates[servoId].speedX = adjustedData1 > adjustedData2 ? adjustedData1 : 0;
                    servoStates[servoId].speedY = adjustedData2 > adjustedData1 ? adjustedData2 : 0;
                    
                    // 根据具体机械臂结构映射XY轴到舵机
                    // 摇杆0控制底座和肩部（舵机0,1），摇杆1控制肘部和手腕（舵机2,3）
                    if(servoId == 0) {
                        // 摇杆0控制底座旋转（舵机0）和肩部（舵机1）
                        servoHub->setServoSpeed(0, adjustedData1);      // X轴控制底座旋转
                        servoHub->setServoSpeed(1, adjustedData2);      // Y轴控制肩部
                    } else if(servoId == 1) {
                        // 摇杆1控制肘部（舵机2）和手腕（舵机3）
                        servoHub->setServoSpeed(2, adjustedData1);      // X轴控制肘部
                        servoHub->setServoSpeed(3, adjustedData2);      // Y轴控制手腕
                    }
                }
            } else if(command == 0x02) { // STOP command
                if(servoId >= 0 && servoId < 4) {
                    servoStates[servoId].active = false;
                    // 停止对应的舵机
                    if(servoId == 0) {
                        servoHub->stopServo(0);  // 停止底座
                        servoHub->stopServo(1);  // 停止肩部
                    } else if(servoId == 1) {
                        servoHub->stopServo(2);  // 停止肘部
                        servoHub->stopServo(3);  // 停止手腕
                    }
                } else {
                    // 停止所有舵机
                    servoHub->stopAllServos();
                    for(int i = 0; i < 4; i++) {
                        servoStates[i].active = false;
                    }
                }
            } else if(command == 0xFF) { // HEARTBEAT command
                lastHeartbeat = millis();  // 更新心跳时间
            }
        }
    }
}

void WebControl::processControl() {
    // 更新舵机位置（在速度控制模式下持续调用）
    servoHub->updateServoPositions();
    
    // 检查是否有不活跃的控制，确保对应舵机已停止
    // 注意：这里只在状态变化时才调用stop，避免重复调用
    static bool prevActive[4] = {false, false, false, false};
    
    for(int i = 0; i < 4; i++) {
        // 只有当活动状态从true变为false时才停止舵机
        if(prevActive[i] && !servoStates[i].active) {
            if(servoHub->isAttached(i*2)) {
                servoHub->stopServo(i*2);
            }
            if(servoHub->isAttached(i*2+1)) {
                servoHub->stopServo(i*2+1);
            }
        }
        prevActive[i] = servoStates[i].active;
    }
    
    // 处理心跳
    handleHeartbeat();
}

void WebControl::handleHeartbeat() {
    unsigned long currentTime = millis();
    
    // 检查是否超过心跳超时时间
    if (clientCount > 0 && (currentTime - lastHeartbeat > heartbeatInterval + 10000)) { // 额外10秒超时
        Serial.println("Heartbeat timeout - stopping all servos");
        // 停止所有舵机
        servoHub->stopAllServos();
        
        // 重置控制状态
        for(int i = 0; i < 4; i++) {
            servoStates[i].active = false;
        }
        
        // 重置客户端计数
        clientCount = 0;
    }
    
    // 检查是否需要发送心跳响应
    if (currentTime - lastHeartbeat > heartbeatInterval && clientCount > 0) {
        // 发送心跳包确认连接仍然活跃
        // 使用二进制心跳包: [0xFF][0x00][0x00][0x00]
        uint8_t heartbeatPacket[4] = {0xFF, 0x00, 0x00, 0x00};
        webSocket->binaryAll(heartbeatPacket, 4);
        lastHeartbeat = currentTime;
        Serial.println("Sent heartbeat to clients");
    }
}

void WebControl::handleInput(const char* data) {
    // 此方法在WebControl中不需要特殊处理，因为WebSocket已经处理了输入
    // 保留此方法以满足接口要求
}

String WebControl::generateWebPage() {
    return R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <title>Servo Control</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <style>
        body { font-family: Arial; text-align: center; margin: 0; padding: 20px; background-color: #f0f0f0; }
        .container { display: flex; flex-wrap: wrap; justify-content: center; gap: 30px; margin-top: 20px; }
        .joystick-container { position: relative; width: 200px; height: 200px; border: 2px solid #3498db; border-radius: 50%; background-color: #ecf0f1; }
        .joystick-handle { position: absolute; width: 50px; height: 50px; background: #e74c3c; border-radius: 50%; cursor: move; top: 75px; left: 75px; box-shadow: 0 0 10px rgba(0,0,0,0.3); }
        .control-group { margin-bottom: 30px; background: white; padding: 20px; border-radius: 10px; box-shadow: 0 2px 10px rgba(0,0,0,0.1); }
        h3 { margin: 10px 0; color: #2c3e50; }
        .status { margin-top: 20px; padding: 10px; background-color: #e7f3ff; border-radius: 5px; }
        .joystick-label { font-size: 14px; color: #7f8c8d; margin-top: 10px; }
    </style>
</head>
<body>
    <h1>四轴机械臂速度控制</h1>
    <p>使用摇杆控制舵机的速度模式，松开摇杆即停止</p>
    
    <div class="container">
        <div class="control-group">
            <h3>摇杆 1 (底座旋转 & 肩部)</h3>
            <div class="joystick-container" id="joystick1">
                <div class="joystick-handle" id="handle1"></div>
            </div>
            <div class="joystick-label">X轴控制底座旋转(舵机0), Y轴控制肩部(舵机1)</div>
        </div>
        
        <div class="control-group">
            <h3>摇杆 2 (肘部 & 手腕)</h3>
            <div class="joystick-container" id="joystick2">
                <div class="joystick-handle" id="handle2"></div>
            </div>
            <div class="joystick-label">X轴控制肘部(舵机2), Y轴控制手腕(舵机3)</div>
        </div>
    </div>

    <script>
        const ws = new WebSocket('ws://' + window.location.hostname + '/ws');
        let heartbeatInterval;
        
        ws.onopen = function(event) {
            console.log('Connected to WebSocket');
            // 启动心跳检测
            startHeartbeat();
        };
        
        ws.onmessage = function(event) {
            // 检测到服务器的心跳响应
            if(event.data instanceof ArrayBuffer) {
                const view = new DataView(event.data);
                if(view.getUint8(0) === 0xFF) {
                    console.log('Received heartbeat from server');
                }
            }
            console.log('Received:', event.data);
        };
        
        ws.onerror = function(error) {
            console.error('WebSocket error:', error);
        };
        
        ws.onclose = function(event) {
            console.log('WebSocket connection closed:', event.code, event.reason);
            // 停止心跳检测
            stopHeartbeat();
        };
        
        // 心跳机制
        function startHeartbeat() {
            // 发送心跳包到服务器
            heartbeatInterval = setInterval(function() {
                const buffer = new ArrayBuffer(4);
                const view = new DataView(buffer);
                view.setUint8(0, 0xFF);  // Heartbeat command
                view.setUint8(1, 0x00);
                view.setUint8(2, 0x00);
                view.setUint8(3, 0x00);
                ws.send(buffer);
                console.log('Sent heartbeat to server');
            }, 25000); // 每25秒发送一次心跳
        }
        
        function stopHeartbeat() {
            if(heartbeatInterval) {
                clearInterval(heartbeatInterval);
                heartbeatInterval = null;
            }
        }
        
        // 发送二进制数据的辅助函数
        function sendBinaryCommand(command, servo, data1, data2) {
            const buffer = new ArrayBuffer(4);
            const view = new DataView(buffer);
            view.setUint8(0, command);  // Command byte
            view.setUint8(1, servo);    // Servo ID
            view.setInt8(2, data1);     // Data 1
            view.setInt8(3, data2);     // Data 2
            ws.send(buffer);
        }
        
        // 摇杆功能
        function setupJoystick(joystickId, handleId, servoIndex) {
            const joystick = document.getElementById(joystickId);
            const handle = document.getElementById(handleId);
            let isDragging = false;
            
            function getJoystickPosition(e) {
                const rect = joystick.getBoundingClientRect();
                const centerX = rect.left + rect.width / 2;
                const centerY = rect.top + rect.height / 2;
                
                let x = e.clientX - centerX;
                let y = e.clientY - centerY;
                
                // 限制在圆形边界内
                const distance = Math.sqrt(x*x + y*y);
                const maxDistance = rect.width / 2 - handle.offsetWidth / 2;
                
                if(distance > maxDistance) {
                    x = (x / distance) * maxDistance;
                    y = (y / distance) * maxDistance;
                }
                
                return {x: Math.round(x), y: Math.round(y)};
            }
            
            function sendControl(x, y) {
                // 将坐标转换为速度值 (-100 到 100)
                const speedX = Math.round((x / (joystick.offsetWidth/2 - handle.offsetWidth/2)) * 100);
                const speedY = Math.round((y / (joystick.offsetHeight/2 - handle.offsetHeight/2)) * 100);
                
                // 发送二进制命令而非JSON
                sendBinaryCommand(1, servoIndex, speedX, -speedY); // 1 = JOYSTICK command
            }
            
            function stopControl() {
                // 发送停止命令
                sendBinaryCommand(2, servoIndex, 0, 0); // 2 = STOP command
            }
            
            handle.addEventListener('mousedown', function(e) {
                isDragging = true;
                e.preventDefault();
            });
            
            document.addEventListener('mousemove', function(e) {
                if(isDragging) {
                    const pos = getJoystickPosition(e);
                    handle.style.left = (pos.x + joystick.offsetWidth/2 - handle.offsetWidth/2) + 'px';
                    handle.style.top = (pos.y + joystick.offsetHeight/2 - handle.offsetHeight/2) + 'px';
                    sendControl(pos.x, pos.y);
                }
            });
            
            document.addEventListener('mouseup', function() {
                if(isDragging) {
                    isDragging = false;
                    // 重置手柄位置
                    handle.style.left = (joystick.offsetWidth/2 - handle.offsetWidth/2) + 'px';
                    handle.style.top = (joystick.offsetHeight/2 - handle.offsetHeight/2) + 'px';
                    stopControl();
                }
            });
            
            // 触摸事件支持
            handle.addEventListener('touchstart', function(e) {
                isDragging = true;
                e.preventDefault();
            });
            
            document.addEventListener('touchmove', function(e) {
                if(isDragging) {
                    const touch = e.touches[0];
                    const pos = getJoystickPosition(touch);
                    handle.style.left = (pos.x + joystick.offsetWidth/2 - handle.offsetWidth/2) + 'px';
                    handle.style.top = (pos.y + joystick.offsetHeight/2 - handle.offsetHeight/2) + 'px';
                    sendControl(pos.x, pos.y);
                }
                e.preventDefault();
            });
            
            document.addEventListener('touchend', function() {
                if(isDragging) {
                    isDragging = false;
                    // 重置手柄位置
                    handle.style.left = (joystick.offsetWidth/2 - handle.offsetWidth/2) + 'px';
                    handle.style.top = (joystick.offsetHeight/2 - handle.offsetHeight/2) + 'px';
                    stopControl();
                }
            });
        }
        
        // 初始化摇杆
        setupJoystick('joystick1', 'handle1', 0);  // 控制舵机0,1
        setupJoystick('joystick2', 'handle2', 1);  // 控制舵机2,3
    </script>
</body>
</html>
    )rawliteral";
}