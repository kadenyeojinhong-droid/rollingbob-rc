#pragma once
#include <stdint.h>

// 与原 demo 的接线一致；左右对应关系以实车为准。
namespace Config {
constexpr char AP_SSID[] = "RollingBob-RC";
constexpr char AP_PASSWORD[] = "change-me-123";
constexpr uint8_t IN1 = 26;
constexpr uint8_t IN2 = 27;
constexpr uint8_t IN3 = 14;
constexpr uint8_t IN4 = 12;
constexpr uint8_t ENA = 25;
constexpr uint8_t ENB = 33;
constexpr uint8_t LEFT_CHANNEL = 0;
constexpr uint8_t RIGHT_CHANNEL = 1;
constexpr uint32_t PWM_HZ = 1000;
constexpr uint8_t DEFAULT_SPEED = 160;

// 若单侧电机方向相反，改为 true，无须改动作函数。
constexpr bool INVERT_LEFT = false;
constexpr bool INVERT_RIGHT = false;
// 左右轮输出校准，只允许衰减，避免超出设定速度。
constexpr uint8_t LEFT_GAIN_PERCENT = 100;
constexpr uint8_t RIGHT_GAIN_PERCENT = 100;
// false：原 demo 的单侧停转；true：左右反转，原地转向。
constexpr bool PIVOT_TURN = false;

constexpr uint32_t DRIVE_TIMEOUT_MS = 500;
constexpr uint32_t MOTOR_TICK_MS = 10;
constexpr uint32_t REVERSE_PAUSE_MS = 30;
// 每 10ms 增减的 PWM 值；0 表示立即达到目标。
constexpr uint8_t RAMP_STEP = 12;
constexpr uint16_t HTTP_PORT = 80;
constexpr uint16_t WS_PORT = 81;
static_assert(LEFT_GAIN_PERCENT <= 100 && RIGHT_GAIN_PERCENT <= 100,
              "Motor gain must be between 0 and 100");
static_assert(sizeof(AP_PASSWORD) >= 9, "AP password needs at least 8 characters");
}  // namespace Config

