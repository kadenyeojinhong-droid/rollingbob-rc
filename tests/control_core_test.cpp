#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "control_core.h"

using Car::Command;
using Car::Controller;
Controller makeController(bool pivot = false, unsigned leftGain = 100, unsigned rightGain = 100) {
  return Controller(500, 30, 12, pivot, leftGain, rightGain, 160);
}
void advance(Controller& car, uint32_t start, uint32_t end) {
  for (uint32_t t = start; t <= end; t += 10) car.tick(t);
}
void checkProtocol() {
  Command command;
  const char* valid[] = {"D F 160", "D B 0", "D S 255", "D L 9", "D R 99"};
  for (const char* value : valid)
    assert(Car::parseCommand(reinterpret_cast<const uint8_t*>(value), strlen(value), command));
  const char* invalid[] = {"", "D F", "D F -1", "D X 160", "D F 256", "D F 999", "D F 2x", "D F 0000", "D F 1 ", "SPD=160", "D F +1"};
  for (const char* value : invalid)
    assert(!Car::parseCommand(reinterpret_cast<const uint8_t*>(value), strlen(value), command));
  const uint8_t embeddedNull[] = {'D',' ','F',' ','1',0,'0'};
  assert(!Car::parseCommand(embeddedNull, sizeof(embeddedNull), command));
}
int main() {
  checkProtocol();
  {
    auto car = makeController();
    assert(car.claim(0, 0));
    assert(!car.claim(1, 0));
    assert(!car.receive(1, {'F',160}, 0));
    assert(car.receive(0, {'F',160}, 0));
    advance(car, 0, 130);
    assert(car.leftOutput() == 160 && car.rightOutput() == 160);
    car.release(1, 140);  // 非控制者断开不影响正在行驶的小车。
    assert(car.driving());
    assert(car.receive(0, {'F',90}, 150));  // 行驶中调速不改变方向。
    advance(car, 150, 220);
    assert(car.direction() == 'F' && car.leftOutput() == 90 && car.rightOutput() == 90);
    assert(car.receive(0, {'S',90}, 221));
    assert(car.leftOutput() == 0 && car.rightOutput() == 0 && car.speed() == 90);
    assert(car.validSession());
  }
  {
    auto car = makeController();
    car.claim(0, 0); car.receive(0, {'F',160}, 0);
    advance(car, 0, 130);
    car.tick(499);
    assert(car.driving());
    car.tick(500);
    assert(!car.driving() && !car.validSession());
    assert(car.leftOutput() == 0 && car.rightOutput() == 0);
    assert(!car.receive(0, {'F',160}, 501));  // 超时后的积压心跳不能重启电机。
    assert(!car.claim(1, 501));
    car.release(0, 502);
    assert(car.claim(1, 502));
    assert(!car.driving());  // 重连不恢复前一次运动。
  }
  {
    auto car = makeController();
    car.claim(0, 0); car.receive(0, {'F',160}, 0);
    advance(car, 0, 130);
    assert(!car.receive(0, {'F',160}, 600));  // 不依赖上一次 tick 的执行时间。
    assert(car.leftOutput() == 0 && !car.validSession());
  }
  {
    auto car = makeController();
    const uint32_t start = UINT32_MAX - 100;
    car.claim(0, start); car.receive(0, {'F',160}, start);
    car.tick(start + 499);
    assert(car.driving());
    car.tick(start + 500);
    assert(!car.driving());  // millis() 回绕仍可正确停车。
  }
  {
    auto car = makeController();
    car.claim(0, 0); car.receive(0, {'F',160}, 0);
    advance(car, 0, 130);
    car.receive(0, {'B',160}, 140); car.tick(140);
    assert(car.leftOutput() == 0 && car.rightOutput() == 0);
    car.tick(169); assert(car.leftOutput() == 0);
    car.tick(170); assert(car.leftOutput() == -12 && car.rightOutput() == -12);
    car.receive(0, {'S',160}, 180);
    car.receive(0, {'F',160}, 181); car.tick(181);
    assert(car.leftOutput() == 0);  // 停止再反向同样遵守换向间隔。
    car.tick(210); assert(car.leftOutput() == 12);
  }
  {
    auto car = makeController();
    car.claim(0, 0); car.receive(0, {'L',160}, 0);
    advance(car, 0, 140);
    assert(car.leftOutput() == 0 && car.rightOutput() == 160);
    car.receive(0, {'R',160}, 150);
    advance(car, 150, 290);
    assert(car.leftOutput() == 160 && car.rightOutput() == 0);
    car.release(0, 300);
    assert(car.owner() == -1 && car.leftOutput() == 0 && car.rightOutput() == 0);
  }
  {
    auto car = makeController(true, 80, 100);
    car.claim(0, 0); car.receive(0, {'L',200}, 0);
    advance(car, 0, 180);
    assert(car.leftOutput() == -160 && car.rightOutput() == 200);
    car.emergencyStop(190);
    assert(car.leftOutput() == 0 && car.rightOutput() == 0 && !car.validSession());
    assert(!car.receive(0, {'R',200}, 191));
  }
  {
    Controller car(500, 30, 0, false, 100, 100, 160);
    car.claim(0, 0); car.receive(0, {'F',255}, 0); car.tick(0);
    assert(car.leftOutput() == 255);
    car.receive(0, {'F',0}, 1); car.tick(1);
    assert(car.leftOutput() == 0 && car.direction() == 'F');
    car.tick(501); assert(!car.validSession());
  }
  puts("PASS: protocol validation, ownership, speed changes, immediate stop, timeout,");
  puts("      stale commands, reconnect, millis rollover, reversal pause, turning, calibration.");
}
