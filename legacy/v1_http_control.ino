#include <WiFi.h>

const char* ssid = "RollingBob-RC";
const char* password = "change-me-123";

WiFiServer server(80);

// Motor control pins
const int IN1 = 26;
const int IN2 = 27;
const int IN3 = 14;
const int IN4 = 12;

// L298N Enable (PWM) pins
const int ENA = 25;  // Left Motor Speed
const int ENB = 33;  // Right Motor Speed

int speedVal = 160;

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
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1, user-scalable=no">
<style>
  html,body{height:100%;margin:0;font-family:Arial;background:#fff;display:flex;align-items:center;justify-content:center;}
  .wrap{width:min(420px,92vw);text-align:center;}
  .pad{position:relative;width:min(320px,80vw);aspect-ratio:1/1;margin:0 auto 20px;}
  .btn{position:absolute;width:32%;aspect-ratio:1/1;border:none;border-radius:999px;background:#2f67ff;box-shadow:0 8px 15px rgba(0,0,0,0.15);display:flex;align-items:center;justify-content:center;color:white;font-size:30px;font-weight:bold;user-select:none;}
  .btn:active{transform:scale(0.92);background:#1e4fd6;}
  .up{left:34%;top:0;} .down{left:34%;bottom:0;} .left{left:0;top:34%;} .right{right:0;top:34%;}
  input[type=range]{width:85%;margin:15px 0;}
</style>
<script>
  function send(cmd) { fetch(cmd).catch(()=>{}); }
  function stop() { send('/S'); }

  window.onload = () => {
    const btns = {
      'btnUp': '/F',
      'btnDown': '/B',
      'btnLeft': '/L',
      'btnRight': '/R'
    };

    Object.keys(btns).forEach(id => {
      const el = document.getElementById(id);
      const path = btns[id];

      const start = (e) => { e.preventDefault(); send(path); };
      const end = (e) => { e.preventDefault(); stop(); };

      el.addEventListener('touchstart', start, {passive: false});
      el.addEventListener('touchend', end, {passive: false});
      el.addEventListener('mousedown', start);
      el.addEventListener('mouseup', end);
    });

    const slider = document.getElementById('spd');
    const label = document.getElementById('spdLabel');
    slider.oninput = () => {
      label.textContent = slider.value;
      fetch('/SPD?val=' + slider.value).catch(()=>{});
    };
  };
</script>
</head>
<body>
  <div class="wrap">
    <div class="pad">
      <button id="btnUp" class="btn up">▲</button>
      <button id="btnLeft" class="btn left">◄</button>
      <button id="btnRight" class="btn right">►</button>
      <button id="btnDown" class="btn down">▼</button>
    </div>
    <div>Speed: <span id="spdLabel">160</span></div>
    <input id="spd" type="range" min="0" max="255" value="160">
  </div>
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
  WiFiClient client = server.available();
  if (!client) return;

  String req = client.readStringUntil('\r');
  client.flush();

  if (req.indexOf("GET /F") != -1) forward();
  else if (req.indexOf("GET /B") != -1) backward();
  else if (req.indexOf("GET /L") != -1) leftTurn();
  else if (req.indexOf("GET /R") != -1) rightTurn();
  else if (req.indexOf("GET /S") != -1) stopMotors();

  int p = req.indexOf("val=");
  if (p != -1) {
    speedVal = constrain(req.substring(p + 4).toInt(), 0, 255);
    setMotorSpeed(speedVal);
  }

  client.print("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nConnection: close\r\n\r\n");
  client.print(HTML);
  client.stop();
}