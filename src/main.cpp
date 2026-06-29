#include <Arduino.h>
#include "ServoHub.h"
#include "WebController.h"

// 创建ServoHub实例，默认I2C地址为0x40
ServoHub servoHub;

// 创建WebControl实例
WebControl webControl(&servoHub);

// I2C设备扫描函数
void scanI2CDevices() {
    Serial.println("Scanning I2C bus for devices...");
    uint8_t error, address;
    int nDevices = 0;

    for(address = 1; address < 127; address++) {
        Wire.begin(4, 5); // SDA=GPIO21, SCL=GPIO22 for ESP32
        Wire.beginTransmission(address);
        error = Wire.endTransmission();

        if (error == 0) {
            Serial.print("I2C device found at address 0x");
            if (address < 16) {
                Serial.print("0");
            }
            Serial.print(address, HEX);
            Serial.println(" !");
            nDevices++;
        }
    }

    if (nDevices == 0) {
        Serial.println("No I2C devices found!");
    } else {
        Serial.println("Done scanning.");
    }
}

void setup2()
{
    Serial.begin(115200);
    Serial.println("Booting up...");

    // ESP32 I2C 引脚初始化 (默认SDA=GPIO4, SCL=GPIO5)
    Wire.begin(4, 5);  // SDA 引脚 GPIO4, SCL 引脚 GPIO5
    Serial.println("I2C initialized on GPIO4 (SDA) and GPIO5 (SCL)");

    Serial.println("PCA9685 Servo Control Test");
    Serial.println("Initializing ServoHub with PCA9685...");

    // 初始化PCA9685
    servoHub.begin();

    Serial.println("PCA9685 initialized with 50Hz frequency");
    Serial.print("Current PWM frequency: ");
    Serial.print(servoHub.getPWMFreq());
    Serial.println(" Hz");
    servoHub.setServoSpeed(0, 100);


}

void loop2()
{
    servoHub.updateServoPositions();
    delay(50);
}

void setup() {
  Serial.begin(115200);
  Serial.println("Booting up...");
  scanI2CDevices();

#if defined(ESP32)
  // ESP32 I2C 引脚初始化 (默认SDA=GPIO4, SCL=GPIO5)
  Wire.begin(4, 5);  // SDA 引脚 GPIO4, SCL 引脚 GPIO5
  Serial.println("I2C initialized on GPIO4 (SDA) and GPIO5 (SCL)");
#elif defined(ESP8266)
  // ESP8266 I2C 引脚初始化 (默认SDA=GPIO4, SCL=GPIO5)
  Wire.begin(3,1);  // 使用默认引脚 D2(GPIO4)=SDA, D1(GPIO5)=SCL
  Serial.println("I2C initialized on D2(SDA) and D1(SCL)");
#endif

  Serial.println("PCA9685 Servo Control Test");
  Serial.println("Initializing ServoHub with PCA9685...");

  // 初始化PCA9685
  servoHub.begin();

  Serial.println("PCA9685 initialized with 50Hz frequency");
  Serial.print("Current PWM frequency: ");
  Serial.print(servoHub.getPWMFreq());
  Serial.println(" Hz");

  // 设置舵机脉冲范围 (标准50Hz servo: 1ms to 2ms)
  servoHub.setServoRange(500, 2500); // 0.5ms to 2.5ms range
  Serial.println("Servo range set to 500-2500 microseconds");

  servoHub.setServoPulse(4, 1542); // 1.5ms pulse

  // 启动WiFi AP模式
  Serial.println("Setting up WiFi Access Point...");
  WiFi.softAP("ESP32-ServoHub", "12345678"); // 创建名为ESP32-ServoHub的热点，密码为12345678
  
  IPAddress IP = WiFi.softAPIP();
  Serial.println("WiFi Access Point started!");
  Serial.print("IP address: http://");
  Serial.println(IP);

  // 启动Web控制
  webControl.begin();
  Serial.println("Web control started");
}

void loop()
{
    // 处理Web控制
    webControl.processControl();

    delay(10);

}

void serialRead()
{
  
  // 检查是否有串口数据传入
  if (Serial.available() > 0) {
      String input = Serial.readStringUntil('\n');
      input.trim(); // 去除首尾空格
      
      // 解析命令格式: servo,channel,angle
      // 例如: "servo,0,90" 表示设置通道0的舵机角度为90度
      int firstComma = input.indexOf(',');
      int secondComma = input.indexOf(',', firstComma + 1);
      
      if (firstComma != -1 && secondComma != -1 && input.startsWith("servo")) {
          String channelStr = input.substring(firstComma + 1, secondComma);
          String angleStr = input.substring(secondComma + 1);
          
          int channel = channelStr.toInt();
          int angle = angleStr.toInt();
          
          // 验证参数
          if (channel >= 0 && channel <= 15 && angle >= 0 && angle <= 180) {
              servoHub.setServoAngle(channel, angle);
              
              Serial.print("Set servo channel ");
              Serial.print(channel);
              Serial.print(" to angle ");
              Serial.print(angle);
              Serial.println(" degrees");
          } else {
              Serial.println("Invalid parameters! Channel: 0-15, Angle: 0-180");
          }
      } else if (input.startsWith("help")) {
          Serial.println("Command format: servo,channel,angle");
          Serial.println("Example: servo,0,90 (set servo on channel 0 to 90 degrees)");
          Serial.println("Channel range: 0-15, Angle range: 0-180");
      } else {
          Serial.println("Unknown command. Type 'help' for command format.");
      }
  }
}