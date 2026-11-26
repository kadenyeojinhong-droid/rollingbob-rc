# RollingBob RC

ESP32 Wi-Fi remote-control car (L298N, two DC motors) driven from a phone browser over WebSocket, with a fail-safe that stops the motors when commands stop arriving.

ESP32 Wi-Fi 遥控小车：手机浏览器通过 WebSocket 控制，指令中断时自动停车。中文说明见 [docs/README_zh.md](docs/README_zh.md)。

## Features

- **Offline web UI** served by the ESP32 itself: touch buttons, keyboard (arrows / WASD, space to stop), live speed slider.
- **Single-controller session**: one page owns the car; a second page sees "in use" and can take over after the first disconnects.
- **Fail-safe**: a dedicated motor task checks every ~10 ms; 500 ms without a valid drive command → PWM off and the session is revoked, so stale queued commands cannot restart the car.
- **Smooth motion**: soft start ramp, zero-PWM pause before reversing, per-side gain calibration, optional pivot turns.
- **Tests**: host-side unit test of the control core (`tests/control_core_test.cpp`) and a browser interaction test against a simulated device (`tests/web_ui_test.cjs`).

## Hardware

| ESP32 GPIO | L298N | Purpose |
|---|---|---|
| 26, 27 | IN1, IN2 | Left motor direction |
| 14, 12 | IN3, IN4 | Right motor direction |
| 25 | ENA | Left motor PWM |
| 33 | ENB | Right motor PWM |

ESP32 and the driver board must share ground.

## Build and run

1. Open this folder in VS Code with PlatformIO.
2. Edit `include/config.h`: set `AP_PASSWORD` (at least 8 characters; the repo ships a placeholder).
3. Build and upload (`pio run -t upload`). Dependencies are pinned: `espressif32@7.1.3`, `links2004/WebSockets@2.7.2`.
4. Join the Wi-Fi `RollingBob-RC`, open **http://192.168.4.1/**, hold a direction to drive, release to stop.

Test with the wheels off the ground first.

## Project history

`legacy/` holds the first two versions, which used plain HTTP requests per button press. The current version replaced them because prefix matching misread `/SPD` as stop, requests piled up, and the timeout depended on the network loop.

## Credits

Built on [arduinoWebSockets](https://github.com/Links2004/arduinoWebSockets) (LGPL-2.1) and [Arduino-ESP32](https://github.com/espressif/arduino-esp32). See [THIRD_PARTY.md](THIRD_PARTY.md).

## License

MIT, see [LICENSE](LICENSE). Third-party libraries keep their own licenses.
