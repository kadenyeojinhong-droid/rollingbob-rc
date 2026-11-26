# GitHub 参考与依赖

## 实际使用的现成库

- **Links2004/arduinoWebSockets，2.7.2**
  - 项目：https://github.com/Links2004/arduinoWebSockets
  - 固定版本源码：https://github.com/Links2004/arduinoWebSockets/tree/2.7.2
  - ESP32 服务端示例：https://github.com/Links2004/arduinoWebSockets/blob/2.7.2/examples/esp32/WebSocketServer/WebSocketServer.ino
  - 作者与版权：Markus Sattler，Copyright (c) 2015 Markus Sattler，见上游源文件。
  - 许可证：LGPL 2.1 或以后版本，依上游源文件声明。
  - 通过 `lib_deps = links2004/WebSockets@2.7.2` 安装，原库未修改。
  - 使用其 WebSocket 服务端、帧收发和 ping/pong 心跳功能。控制策略和网页交互针对现有小车另行实现。

- **Espressif Arduino-ESP32**
  - 项目：https://github.com/espressif/arduino-esp32
  - `WebServer`：https://github.com/espressif/arduino-esp32/tree/2.0.17/libraries/WebServer
  - 由 PlatformIO 开发框架提供 Wi-Fi、HTTP 服务器、PWM 和 FreeRTOS 接口，许可证见对应上游文件。

本交付以工程源代码为主。依赖下载保留上游许可文件；如另行分发编译后的设备固件，应遵循所使用依赖的许可要求。

## 检索和阅读的相似小车项目

1. **galib556/esp32-smartcar**
   - https://github.com/galib556/esp32-smartcar
   - 阅读 `phase1_manual_wifi/phase1_manual_wifi.ino`。
   - ESP32 热点、L298N、内嵌网页与有符号左右电机输出的思路相近。
   - 接线和转向行为与现有 demo 不同，所读代码未实现本版的控制超时会话撤销。
   - 作为结构参考，没有整段复制该项目源码。

2. **Sensor-Driven-Automation/ESP32-WebSocket-RC-Car**
   - https://github.com/Sensor-Driven-Automation/ESP32-WebSocket-RC-Car
   - 阅读仓库说明中的 HTTP 网页 + WebSocket 控制、触屏和键盘方案。
   - 其联网模式、引脚与本车不同；没有将该项目的整套代码直接替换进本车。

选择方式：参考相似小车项目的结构，直接复用维护中的 WebSocket 协议库，再为当前车辆实现与验证电机控制和停车逻辑。GitHub 上有可用代码不等于可以跳过接线核对或实车测试。

