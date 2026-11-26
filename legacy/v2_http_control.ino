#include <WiFi.h>

const char* ssid = "RollingBob-RC";
const char* password = "change-me-123";
//possible ip: http://192.168.4.1/

WiFiServer server(80);

// Motor control pins
const int IN1 = 26;
const int IN2 = 27;
const int IN3 = 14;
const int IN4 = 12;

// L298N Enable (PWM) pins
const int ENA = 25;  // Left Motor Speed
const int ENB = 33;  // Right Motor Speed

int speedVal = 160; // Speed
unsigned long lastDriveCommand = 0;
const unsigned long driveTimeout = 500;
bool isMoving = false;
// stop while no command received for 500ms

void setMotorSpeed(int spd) {
  #if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcWrite(ENA, spd);
    ledcWrite(ENB, spd);
  #else
    ledcWrite(0, spd); // Channel 0 -> ENA
    ledcWrite(1, spd); // Channel 1 -> ENB
  #endif
}

void stopMotors() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
  setMotorSpeed(0);
}

void forward() {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
  setMotorSpeed(speedVal);
}

void backward() {
  digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH);
  setMotorSpeed(speedVal);
}

void leftTurn() {
  digitalWrite(IN1, LOW);  digitalWrite(IN2, LOW);  // Left motor stopped
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);  // Right motor forward
  setMotorSpeed(speedVal);
}

void rightTurn() {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);  // Left motor forward
  digitalWrite(IN3, LOW);  digitalWrite(IN4, LOW);  // Right motor stopped
  setMotorSpeed(speedVal);
}

const char HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport"
        content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no, viewport-fit=cover">

  <title>RollingBob RC</title>

  <style>
    * {
      box-sizing: border-box;
      -webkit-tap-highlight-color: transparent;
      user-select: none;
      -webkit-user-select: none;
    }

    html, body {
      margin: 0;
      min-height: 100%;
      font-family: Arial, sans-serif;
      background: #111827;
      color: white;
      overscroll-behavior: none;
    }

    body {
      display: flex;
      justify-content: center;
      align-items: center;
      padding: 20px;
    }

    .wrap {
      width: min(430px, 100%);
      text-align: center;
    }

    h1 {
      margin: 0 0 8px;
      font-size: 26px;
    }

    .status {
      color: #9ca3af;
      margin-bottom: 20px;
      font-size: 14px;
    }

    .pad {
      display: grid;
      grid-template-columns: 1fr 1fr 1fr;
      grid-template-rows: 1fr 1fr 1fr;
      gap: 12px;
      width: min(340px, 88vw);
      aspect-ratio: 1 / 1;
      margin: auto;
    }

    .btn {
      border: 0;
      border-radius: 24px;
      background: #2563eb;
      color: white;
      font-size: 42px;
      font-weight: bold;
      touch-action: none;
      cursor: pointer;
      box-shadow: 0 6px 0 #163f9e;
      transition: transform 0.05s, background 0.05s;
    }

    .btn.active {
      transform: translateY(4px);
      box-shadow: 0 2px 0 #163f9e;
      background: #1d4ed8;
    }

    #up {
      grid-column: 2;
      grid-row: 1;
    }

    #left {
      grid-column: 1;
      grid-row: 2;
    }

    #stop {
      grid-column: 2;
      grid-row: 2;
      background: #dc2626;
      box-shadow: 0 6px 0 #7f1d1d;
      font-size: 20px;
    }

    #right {
      grid-column: 3;
      grid-row: 2;
    }

    #down {
      grid-column: 2;
      grid-row: 3;
    }

    .speedBox {
      margin-top: 28px;
      background: #1f2937;
      border-radius: 18px;
      padding: 18px;
    }

    .speedValue {
      font-size: 22px;
      font-weight: bold;
      margin-bottom: 12px;
    }

    input[type="range"] {
      width: 100%;
      height: 32px;
    }

    .hint {
      margin-top: 14px;
      color: #9ca3af;
      font-size: 12px;
    }
  </style>
</head>

<body>
<div class="wrap">

  <h1>RollingBob RC</h1>
  <div class="status">Wi-Fi Remote Control</div>

  <div class="pad">
    <button id="up" class="btn">&#9650;</button>
    <button id="left" class="btn">&#9664;</button>

    <button id="stop">STOP</button>

    <button id="right" class="btn">&#9654;</button>
    <button id="down" class="btn">&#9660;</button>
  </div>

  <div class="speedBox">
    <div class="speedValue">
      Speed: <span id="spdLabel">160</span>
    </div>

    <input
      id="spd"
      type="range"
      min="0"
      max="255"
      value="160"
    >

    <div class="hint">
      Arrow keys / WASD are also supported
    </div>
  </div>

</div>

<script>
  let holdTimer = null;
  let currentCommand = null;

  function send(path) {
    fetch(path, {
      cache: "no-store"
    }).catch(() => {});
  }

  function startMove(path, button) {
    stopMove();

    currentCommand = path;

    button.classList.add("active");

    // immediately send once
    send(path);

    // repeatedly send while held
    holdTimer = setInterval(() => {
      if (currentCommand) {
        send(currentCommand);
      }
    }, 150);
  }

  function stopMove() {
    if (holdTimer !== null) {
      clearInterval(holdTimer);
      holdTimer = null;
    }

    currentCommand = null;

    document.querySelectorAll(".btn").forEach(btn => {
      btn.classList.remove("active");
    });

    send("/S");
  }

  const controls = [
    ["up",    "/F"],
    ["down",  "/B"],
    ["left",  "/L"],
    ["right", "/R"]
  ];

  controls.forEach(([id, path]) => {
    const button = document.getElementById(id);

    button.addEventListener("pointerdown", (event) => {
      event.preventDefault();

      button.setPointerCapture(event.pointerId);
      startMove(path, button);
    });

    button.addEventListener("pointerup", stopMove);
    button.addEventListener("pointercancel", stopMove);
    button.addEventListener("lostpointercapture", stopMove);
  });

  document.getElementById("stop").addEventListener("click", stopMove);

  const slider = document.getElementById("spd");
  const label = document.getElementById("spdLabel");

  slider.addEventListener("input", () => {
    label.textContent = slider.value;
    send("/SPD?val=" + slider.value);
  });

  const keyMap = {
    ArrowUp:    ["/F", "up"],
    w:          ["/F", "up"],
    W:          ["/F", "up"],

    ArrowDown:  ["/B", "down"],
    s:          ["/B", "down"],
    S:          ["/B", "down"],

    ArrowLeft:  ["/L", "left"],
    a:          ["/L", "left"],
    A:          ["/L", "left"],

    ArrowRight: ["/R", "right"],
    d:          ["/R", "right"],
    D:          ["/R", "right"]
  };

  document.addEventListener("keydown", (event) => {
    if (event.repeat) return;

    const item = keyMap[event.key];

    if (item) {
      event.preventDefault();

      const [path, buttonId] = item;
      startMove(path, document.getElementById(buttonId));
    }

    if (event.key === " ") {
      event.preventDefault();
      stopMove();
    }
  });

  document.addEventListener("keyup", (event) => {
    if (keyMap[event.key]) {
      event.preventDefault();
      stopMove();
    }
  });

  window.addEventListener("blur", stopMove);

  document.addEventListener("visibilitychange", () => {
    if (document.hidden) {
      stopMove();
    }
  });
</script>

</body>
</html>
)rawliteral";

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== RollingBob-RC Starting ===");

  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  pinMode(ENA, OUTPUT); pinMode(ENB, OUTPUT);

  // Cross-version PWM Initialization
  #if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcAttach(ENA, 1000, 8);
    ledcAttach(ENB, 1000, 8);
  #else
    ledcSetup(0, 1000, 8); // Channel 0, 1kHz, 8-bit
    ledcSetup(1, 1000, 8); // Channel 1, 1kHz, 8-bit
    ledcAttachPin(ENA, 0);
    ledcAttachPin(ENB, 1);
  #endif

  stopMotors();

  WiFi.disconnect(true);
  delay(100);

  if (WiFi.softAP(ssid, password)) {
    Serial.println("✅ AP Started Successfully!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.softAPIP());
  } else {
    Serial.println("❌ Failed to start AP!");
  }

  server.begin();
}

void loop() {
if (isMoving && millis() - lastDriveCommand > driveTimeout) {
    stopMotors();
    isMoving = false;
  }

  WiFiClient client = server.available();

  if (!client) {
    return;
  }

  String req = client.readStringUntil('\r');
  client.flush();

  if (req.indexOf("GET /F") != -1) {
  forward();
  lastDriveCommand = millis();
  isMoving = true;
}
else if (req.indexOf("GET /B") != -1) {
  backward();
  lastDriveCommand = millis();
  isMoving = true;
}
else if (req.indexOf("GET /L") != -1) {
  leftTurn();
  lastDriveCommand = millis();
  isMoving = true;
}
else if (req.indexOf("GET /R") != -1) {
  rightTurn();
  lastDriveCommand = millis();
  isMoving = true;
}
else if (req.indexOf("GET /S") != -1) {
  stopMotors();
  isMoving = false;
}

  int p = req.indexOf("val=");
  if (p != -1) {
    speedVal = constrain(req.substring(p + 4).toInt(), 0, 255);
    setMotorSpeed(speedVal);
  }

  client.print(
  "HTTP/1.1 200 OK\r\n"
  "Content-Type: text/html; charset=UTF-8\r\n"
  "Cache-Control: no-store\r\n"
  "Connection: close\r\n"
  "\r\n"
);
  client.print(HTML);
  client.stop();
}