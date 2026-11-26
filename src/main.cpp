#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <esp_arduino_version.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include "config.h"
#include "control_core.h"
#include "web_ui.h"

// 网页服务器：只负责页面、状态查询与紧急停车。
// WebSocket：复用 Links2004/arduinoWebSockets 的协议实现，承载有序控制指令。
WebServer server(Config::HTTP_PORT);
WebSocketsServer webSocket(Config::WS_PORT);
Car::Controller controller(Config::DRIVE_TIMEOUT_MS, Config::REVERSE_PAUSE_MS,
    Config::RAMP_STEP, Config::PIVOT_TURN, Config::LEFT_GAIN_PERCENT,
    Config::RIGHT_GAIN_PERCENT, Config::DEFAULT_SPEED);
SemaphoreHandle_t motorMutex = nullptr;
bool pwmReady = false;
int appliedLeft = 0;
int appliedRight = 0;

void writePwm(bool left, uint8_t duty) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(left ? Config::ENA : Config::ENB, duty);
#else
  ledcWrite(left ? Config::LEFT_CHANNEL : Config::RIGHT_CHANNEL, duty);
#endif
}

void writeMotor(bool left, int output, int previous) {
  const uint8_t pinA = left ? Config::IN1 : Config::IN3;
  const uint8_t pinB = left ? Config::IN2 : Config::IN4;
  if (output == previous) return;
  const int nextSign = (output > 0) - (output < 0);
  const int oldSign = (previous > 0) - (previous < 0);
  if (nextSign != oldSign) {
    writePwm(left, 0);  // 禁止在使能状态下切换方向。
    digitalWrite(pinA, output > 0 ? HIGH : LOW);
    digitalWrite(pinB, output < 0 ? HIGH : LOW);
  }
  writePwm(left, static_cast<uint8_t>(output < 0 ? -output : output));
}

// 调用者必须持有 motorMutex；互斥区内绝不做网络读写或延时。
void applyOutputsLocked() {
  const int left = controller.leftOutput() * (Config::INVERT_LEFT ? -1 : 1);
  const int right = controller.rightOutput() * (Config::INVERT_RIGHT ? -1 : 1);
  writeMotor(true, left, appliedLeft);
  writeMotor(false, right, appliedRight);
  appliedLeft = left;
  appliedRight = right;
}

struct Snapshot {
  int owner;
  bool validSession;
  bool driving;
  uint8_t speed;
  char direction;
  int left;
  int right;
};

Snapshot snapshot() {
  xSemaphoreTake(motorMutex, portMAX_DELAY);
  Snapshot state{controller.owner(), controller.validSession(), controller.driving(),
                 controller.speed(), controller.direction(), controller.leftOutput(),
                 controller.rightOutput()};
  xSemaphoreGive(motorMutex);
  return state;
}

void encodeState(char* buffer, size_t capacity, const char* type, const Snapshot& state) {
  snprintf(buffer, capacity,
      "{\"type\":\"%s\",\"speed\":%u,\"direction\":\"%c\",\"left\":%d,\"right\":%d,\"driving\":%s}",
      type, state.speed, state.direction, state.left, state.right,
      state.driving ? "true" : "false");
}

void sendState(uint8_t client, const char* type) {
  const Snapshot state = snapshot();
  char response[192];
  encodeState(response, sizeof(response), type, state);
  webSocket.sendTXT(client, response);  // 已离开互斥区，慢网络不会阻塞停车任务。
}

void releaseClient(uint8_t client) {
  xSemaphoreTake(motorMutex, portMAX_DELAY);
  controller.release(client, millis());
  applyOutputsLocked();
  xSemaphoreGive(motorMutex);
}

void invalidateClient(uint8_t client, const char* reason) {
  xSemaphoreTake(motorMutex, portMAX_DELAY);
  if (controller.owner() == client) controller.emergencyStop(millis());
  applyOutputsLocked();
  xSemaphoreGive(motorMutex);
  sendState(client, reason);
  webSocket.disconnect(client);
}

void onWebSocket(uint8_t client, WStype_t type, uint8_t* payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED: {
      xSemaphoreTake(motorMutex, portMAX_DELAY);
      const bool claimed = controller.claim(client, millis());
      applyOutputsLocked();
      xSemaphoreGive(motorMutex);
      if (claimed) {
        sendState(client, "ready");
        Serial.printf("Controller connected: %u\n", client);
      } else {
        webSocket.sendTXT(client, "{\"type\":\"busy\"}");
        webSocket.disconnect(client);
      }
      break;
    }
    case WStype_DISCONNECTED:
      releaseClient(client);
      Serial.printf("Controller disconnected: %u\n", client);
      break;
    case WStype_TEXT: {
      // P 只查询状态，不视为运动心跳。
      if (length == 1 && payload[0] == 'P') {
        xSemaphoreTake(motorMutex, portMAX_DELAY);
        controller.expire(millis());
        const bool allowed = controller.owner() == client && controller.validSession();
        applyOutputsLocked();
        xSemaphoreGive(motorMutex);
        if (allowed) sendState(client, "state");
        else invalidateClient(client, "expired");
        break;
      }
      Car::Command command;
      if (!Car::parseCommand(payload, length, command)) {
        invalidateClient(client, "error");
        break;
      }
      xSemaphoreTake(motorMutex, portMAX_DELAY);
      const bool accepted = controller.receive(client, command, millis());
      // S 立即停车；运动输出和缓启动由电机任务推进。
      applyOutputsLocked();
      xSemaphoreGive(motorMutex);
      if (accepted) sendState(client, "state");
      else invalidateClient(client, "expired");
      break;
    }
    case WStype_BIN:
    case WStype_ERROR:
    case WStype_FRAGMENT_TEXT_START:
    case WStype_FRAGMENT_BIN_START:
    case WStype_FRAGMENT:
    case WStype_FRAGMENT_FIN:
      invalidateClient(client, "error");
      break;
    default: break;  // WebSocket 的 ping/pong 交给库处理。
  }
}

void motorTask(void*) {
  TickType_t lastWake = xTaskGetTickCount();
  for (;;) {
    xSemaphoreTake(motorMutex, portMAX_DELAY);
    controller.tick(millis());
    applyOutputsLocked();
    xSemaphoreGive(motorMutex);
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(Config::MOTOR_TICK_MS));
  }
}

void haltStartup(const char* reason) {
  digitalWrite(Config::IN1, LOW); digitalWrite(Config::IN2, LOW);
  digitalWrite(Config::IN3, LOW); digitalWrite(Config::IN4, LOW);
  if (pwmReady) { writePwm(true, 0); writePwm(false, 0); }
  Serial.println(reason);
  for (;;) delay(1000);
}

void serviceExpiredSession() {
  const Snapshot state = snapshot();
  if (state.owner >= 0 && !state.validSession) {
    sendState(static_cast<uint8_t>(state.owner), "expired");
    webSocket.disconnect(static_cast<uint8_t>(state.owner));
  }
}

void setup() {
  Serial.begin(115200);
  const uint8_t pins[] = {Config::IN1, Config::IN2, Config::IN3, Config::IN4, Config::ENA, Config::ENB};
  for (uint8_t pin : pins) { pinMode(pin, OUTPUT); digitalWrite(pin, LOW); }
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  const bool leftReady = ledcAttach(Config::ENA, Config::PWM_HZ, 8);
  const bool rightReady = ledcAttach(Config::ENB, Config::PWM_HZ, 8);
  pwmReady = leftReady && rightReady;
#else
  const double leftHz = ledcSetup(Config::LEFT_CHANNEL, Config::PWM_HZ, 8);
  const double rightHz = ledcSetup(Config::RIGHT_CHANNEL, Config::PWM_HZ, 8);
  ledcAttachPin(Config::ENA, Config::LEFT_CHANNEL);
  ledcAttachPin(Config::ENB, Config::RIGHT_CHANNEL);
  pwmReady = leftHz > 0 && rightHz > 0;
#endif
  if (!pwmReady) haltStartup("PWM setup failed; motors disabled.");
  writePwm(true, 0); writePwm(false, 0);
  motorMutex = xSemaphoreCreateMutex();
  if (!motorMutex) haltStartup("Motor mutex failed; motors disabled.");
  if (xTaskCreate(motorTask, "car-motors", 3072, nullptr, 3, nullptr) != pdPASS)
    haltStartup("Motor task failed; motors disabled.");

  WiFi.mode(WIFI_AP);
  const IPAddress apIP(192, 168, 4, 1);
  const IPAddress subnet(255, 255, 255, 0);
  if (!WiFi.softAPConfig(apIP, apIP, subnet) ||
      !WiFi.softAP(Config::AP_SSID, Config::AP_PASSWORD, 1, false, 4))
    haltStartup("Wi-Fi AP failed; motors disabled.");

  server.on("/", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-store");
    // 一次性页面响应；运动期间不会反复发送整个页面。
    String page(FPSTR(WEB_UI));
    page.replace("__WS_PORT__", String(Config::WS_PORT));
    server.send(200, "text/html; charset=utf-8", page);
  });
  server.on("/api/status", HTTP_GET, []() {
    char response[192];
    encodeState(response, sizeof(response), "state", snapshot());
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", response);
  });
  server.on("/api/stop", HTTP_POST, []() {
    xSemaphoreTake(motorMutex, portMAX_DELAY);
    controller.emergencyStop(millis());
    applyOutputsLocked();
    xSemaphoreGive(motorMutex);
    server.send(200, "application/json", "{\"stopped\":true}");
  });
  server.on("/favicon.ico", HTTP_GET, []() { server.send(204, "text/plain", ""); });
  server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });
  server.begin();
  webSocket.begin();
  webSocket.onEvent(onWebSocket);
  // 用于回收空闲的失联连接；运动停车使用独立的 500ms 超时。
  webSocket.enableHeartbeat(1000, 1000, 2);
  Serial.printf("\nRollingBob ready\nWi-Fi: %s\nOpen: http://%s/\n",
                Config::AP_SSID, WiFi.softAPIP().toString().c_str());
}

void loop() {
  serviceExpiredSession();
  webSocket.loop();
  serviceExpiredSession();
  server.handleClient();
  delay(1);
}
