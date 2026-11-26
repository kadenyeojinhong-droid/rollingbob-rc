#pragma once
#include <stddef.h>
#include <stdint.h>

// 独立于 Arduino 的协议和电机状态逻辑，便于在电脑上验证停车边界。
namespace Car {
inline bool validDirection(char direction) {
  return direction == 'F' || direction == 'B' || direction == 'L' ||
         direction == 'R' || direction == 'S';
}

struct Command {
  Command(char directionValue = 'S', uint8_t speedValue = 0)
      : direction(directionValue), speed(speedValue) {}
  char direction;
  uint8_t speed;
};

// 固定协议：D F 160。只接收完整文本帧，不接受负数、溢出或尾随垃圾。
inline bool parseCommand(const uint8_t* bytes, size_t length, Command& out) {
  if (length < 5 || length > 7 || bytes[0] != 'D' || bytes[1] != ' ' ||
      !validDirection(static_cast<char>(bytes[2])) || bytes[3] != ' ') return false;
  unsigned value = 0;
  for (size_t i = 4; i < length; ++i) {
    if (bytes[i] < '0' || bytes[i] > '9') return false;
    value = value * 10 + bytes[i] - '0';
  }
  if (value > 255) return false;
  out.direction = static_cast<char>(bytes[2]);
  out.speed = static_cast<uint8_t>(value);
  return true;
}

struct Wheel {
  int output = 0;
  int lastSign = 0;
  uint32_t zeroSince = 0;
};

class Controller {
 public:
  Controller(uint32_t timeoutMs, uint32_t reversePauseMs, unsigned rampStep,
             bool pivotTurn, unsigned leftGain, unsigned rightGain,
             uint8_t initialSpeed)
      : timeoutMs_(timeoutMs), reversePauseMs_(reversePauseMs),
        rampStep_(rampStep), pivotTurn_(pivotTurn), leftGain_(leftGain),
        rightGain_(rightGain), speed_(initialSpeed) {}

  bool claim(int client, uint32_t now) {
    if (owner_ != -1) return false;
    halt(now);
    owner_ = client;
    validSession_ = true;
    lastDrive_ = now;
    return true;
  }

  bool receive(int client, const Command& command, uint32_t now) {
    expire(now);  // 即使网络处理刚恢复，也不能用旧连接重新启动。
    if (client != owner_ || !validSession_ || !validDirection(command.direction)) return false;
    speed_ = command.speed;
    if (command.direction == 'S') {
      halt(now);
    } else {
      direction_ = command.direction;
      driving_ = true;
      lastDrive_ = now;
    }
    return true;
  }

  bool expire(uint32_t now) {
    if (!driving_ || static_cast<uint32_t>(now - lastDrive_) < timeoutMs_) return false;
    halt(now);
    validSession_ = false;
    return true;
  }

  void release(int client, uint32_t now) {
    if (client != owner_) return;
    halt(now);
    owner_ = -1;
    validSession_ = false;
  }

  void emergencyStop(uint32_t now) {
    halt(now);
    validSession_ = false;
  }

  void tick(uint32_t now) {
    expire(now);
    int left = 0;
    int right = 0;
    switch (direction_) {
      case 'F': left = speed_; right = speed_; break;
      case 'B': left = -speed_; right = -speed_; break;
      case 'L': left = pivotTurn_ ? -speed_ : 0; right = speed_; break;
      case 'R': left = speed_; right = pivotTurn_ ? -speed_ : 0; break;
      default: break;
    }
    advance(left_, left * static_cast<int>(leftGain_) / 100, now);
    advance(right_, right * static_cast<int>(rightGain_) / 100, now);
  }

  int owner() const { return owner_; }
  bool validSession() const { return validSession_; }
  bool driving() const { return driving_; }
  uint8_t speed() const { return speed_; }
  char direction() const { return direction_; }
  int leftOutput() const { return left_.output; }
  int rightOutput() const { return right_.output; }

 private:
  static int sign(int value) { return (value > 0) - (value < 0); }
  void zero(Wheel& wheel, uint32_t now) {
    if (wheel.output != 0) wheel.zeroSince = now;
    wheel.output = 0;
  }
  void halt(uint32_t now) {
    direction_ = 'S';
    driving_ = false;
    zero(left_, now);
    zero(right_, now);
  }
  void advance(Wheel& wheel, int target, uint32_t now) {
    if (target == 0) { zero(wheel, now); return; }
    const int targetSign = sign(target);
    if (wheel.output != 0 && sign(wheel.output) != targetSign) {
      zero(wheel, now);  // 先去掉 PWM，再等待换向间隔。
      return;
    }
    if (wheel.output == 0 && wheel.lastSign != 0 && wheel.lastSign != targetSign &&
        static_cast<uint32_t>(now - wheel.zeroSince) < reversePauseMs_) return;
    if (rampStep_ == 0) {
      wheel.output = target;
    } else {
      const int step = static_cast<int>(rampStep_);
      const int difference = target - wheel.output;
      wheel.output += difference > step ? step : (difference < -step ? -step : difference);
    }
    if (wheel.output != 0) wheel.lastSign = sign(wheel.output);
  }

  uint32_t timeoutMs_;
  uint32_t reversePauseMs_;
  unsigned rampStep_;
  bool pivotTurn_;
  unsigned leftGain_;
  unsigned rightGain_;
  int owner_ = -1;
  bool validSession_ = false;
  bool driving_ = false;
  uint32_t lastDrive_ = 0;
  uint8_t speed_;
  char direction_ = 'S';
  Wheel left_;
  Wheel right_;
};
}  // namespace Car
