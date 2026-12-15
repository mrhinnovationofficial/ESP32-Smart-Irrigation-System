/*
  ============================================================
  Project: ESP32 IoT Smart Irrigation & Plant Health Monitoring
  Developer: MRH Innovation - Hammadh
  ============================================================
*/

/*
ESP32 IoT Smart Irrigation System

This code controls the complete smart irrigation system,
including sensor monitoring, automatic watering, OLED display, LED indicators and a Wi-Fi-based web dashboard.
*/

/*
Required Libraries

• WiFi.h – Creates the ESP32 Wi-Fi network.
• WebServer.h – Handles web server requests.
• Wire.h – Enables I2C communication.
• DHT.h – Reads temperature and humidity.
• Adafruit_GFX.h – Provides graphics functions.
• Adafruit_SSD1306.h – Controls the OLED display.
*/

#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <DHT.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

/*
Pin Configuration & System Settings

Defines the GPIO pins for the soil moisture sensor, DHT11, relay, LEDs and buzzer.
Also configures the soil moisture calibration values, watering thresholds, sensor reading interval and maximum pump running time.
*/

const int SoilPIN = 34;
const int DHTPIN = 4;
const int RelayPIN = 26;

const int REDLED = 16;
const int GreenLED = 17;
const int YellowLED = 18;
const int BlueLED = 19;
const int BuzzerPIN = 25;

#define DHT_TYPE DHT11

const int RELAY_ON = HIGH;
const int RELAY_OFF = LOW;

const int SOIL_DRY_RAW = 3000;
const int SOIL_WET_RAW = 1400;

const int DRY_THRESHOLD = 35;
const int WET_THRESHOLD = 45;

const unsigned long MAX_PUMP_TIME = 10000UL;
const unsigned long SENSOR_INTERVAL = 2000UL;

DHT dht(DHTPIN, DHT_TYPE);
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
WebServer server(80);

const char* WIFI_NAME = "Your_WiFi_Name";
const char* WIFI_PASSWORD = "WiFi_Password";

/*
System Variables

Stores sensor readings, temperature, humidity and system status.
Boolean variables manage automatic mode, manual mode, pump operation and safety timeout protection.
*/

int soilRaw = 0;
int soilPercent = 0;

float temperature = 0;
float humidity = 0;

bool dhtValid = false;
bool oledReady = false;

bool autoMode = true;
bool manualPumpRequest = false;
bool pumpOn = false;
bool pumpTimedOut = false;

unsigned long pumpStartTime = 0;
unsigned long lastSensorRead = 0;

/*
Soil Moisture Measurement

Reads the analog value from the soil moisture sensor.
Converts the raw sensor reading into a percentage using calibrated dry and wet values.
The final percentage is limited to a range of 0–100%.
*/

int readSoil() {
  soilRaw = analogRead(SoilPIN);

  int percent = map(soilRaw, SOIL_DRY_RAW, SOIL_WET_RAW, 0, 100);
  percent = constrain(percent, 0, 100);

  return percent;
}

/*
Sensor Data Collection

Collects soil moisture, temperature and air humidity readings.
The DHT11 readings are checked for errors before updating the stored values.
Sensor information is also printed to the Serial Monitor for debugging.
*/

void readSensors() {
  soilPercent = readSoil();

  float newTemperature = dht.readTemperature();
  float newHumidity = dht.readHumidity();

  dhtValid = !isnan(newTemperature) && !isnan(newHumidity);

  if (dhtValid) {
    temperature = newTemperature;
    humidity = newHumidity;
  }

  Serial.print("Soil raw: ");
  Serial.print(soilRaw);

  Serial.print(" | Soil: ");
  Serial.print(soilPercent);
  Serial.print("%");

  if (dhtValid) {
    Serial.print(" | Temperature: ");
    Serial.print(temperature);
    Serial.print(" C | Humidity: ");
    Serial.print(humidity);
    Serial.print("%");
  } else {
    Serial.print(" | DHT11 reading failed");
  }

  Serial.println();
}

/*
Intelligent Pump Control

The system supports two operating modes:
• Automatic Mode – Starts watering when soil moisture reaches 35% or below.
• Manual Mode – Allows the user to control the pump through the web dashboard.

Watering stops when soil moisture reaches 45% or above in automatic mode.
A 10-second maximum running time provides additional pump protection.
*/

void controlPump() {
  bool pumpRequest = false;

  if (autoMode) {
    if (soilPercent <= DRY_THRESHOLD && !pumpTimedOut) {
      pumpRequest = true;
    }

    if (soilPercent >= WET_THRESHOLD) {
      pumpRequest = false;
      pumpTimedOut = false;
    }
  } else {
    pumpRequest = manualPumpRequest && !pumpTimedOut;
  }

  if (pumpOn && millis() - pumpStartTime >= MAX_PUMP_TIME) {
    pumpTimedOut = true;
    manualPumpRequest = false;
    pumpRequest = false;

    Serial.println("Pump timeout! Pump stopped.");
  }

  if (pumpRequest && !pumpOn) {
    pumpOn = true;
    pumpStartTime = millis();

    digitalWrite(RelayPIN, RELAY_ON);
    Serial.println("Pump ON");
  }

  if (!pumpRequest && pumpOn) {
    pumpOn = false;

    digitalWrite(RelayPIN, RELAY_OFF);
    Serial.println("Pump OFF");
  }
}

/*
Visual & Audio Indicators

Four LEDs indicate different system conditions:
• Red – Pump safety timeout.
• Green – System ready and pump stopped.
• Yellow – Low soil moisture.
• Blue – Water pump running.
The buzzer activates when pump timeout protection is triggered.
*/

void updateLEDs() {
  digitalWrite(REDLED, pumpTimedOut ? HIGH : LOW);
  digitalWrite(GreenLED, (!pumpOn && !pumpTimedOut) ? HIGH : LOW);
  digitalWrite(YellowLED, soilPercent <= DRY_THRESHOLD ? HIGH : LOW);
  digitalWrite(BlueLED, pumpOn ? HIGH : LOW);
  digitalWrite(BuzzerPIN, pumpTimedOut ? HIGH : LOW);
}

/*
Real-Time OLED Monitoring

Displays important system information:
• Soil moisture percentage
• Temperature
• Air humidity
• Pump status
• Operating mode
• Pump timeout warning

This allows users to monitor the system directly without opening the web dashboard.
*/

void updateOLED() {
  if (!oledReady) return;

  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);

  oled.println("SMART IRRIGATION");
  oled.println("----------------");

  oled.print("Soil: ");
  oled.print(soilPercent);
  oled.println("%");

  if (dhtValid) {
    oled.print("Temp: ");
    oled.print(temperature, 1);
    oled.println(" C");

    oled.print("Humidity: ");
    oled.print(humidity, 1);
    oled.println("%");
  } else {
    oled.println("DHT11: Error");
  }

  oled.print("Pump: ");
  oled.println(pumpOn ? "ON" : "OFF");

  oled.print("Mode: ");
  oled.println(autoMode ? "AUTO" : "MANUAL");

  if (pumpTimedOut) {
    oled.println("Pump timeout!");
  }

  oled.display();
}

//Web Page
const char webpage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="theme-color" content="#244b35">
<title>Smart Irrigation | Plant Care</title>

<style>
:root {
  --forest: #244b35;
  --forest-dark: #183b29;
  --green: #477653;
  --sage: #e5eddf;
  --cream: #f7f6ef;
  --white: #ffffff;
  --text: #293b30;
  --muted: #778478;
  --border: #e4e8df;
  --amber: #a66b19;
  --amber-bg: #fbf0d9;
  --red: #b33f3f;
  --red-bg: #f9e8e5;
  --shadow: 0 5px 22px rgba(35, 65, 43, 0.055);
}

* { box-sizing: border-box; }

body {
  margin: 0;
  font-family: -apple-system, BlinkMacSystemFont, "Segoe UI",
               Roboto, Arial, sans-serif;
  background: var(--cream);
  color: var(--text);
  line-height: 1.5;
}

button { font: inherit; }

.topbar {
  background: var(--forest);
  color: white;
  padding: 26px 22px;
}

.topbar-inner, main, .footer-inner {
  width: min(1120px, 100%);
  margin: auto;
}

.brand {
  display: flex;
  align-items: center;
  gap: 14px;
}

.brand-icon {
  width: 52px;
  height: 52px;
  display: grid;
  place-items: center;
  background: rgba(255,255,255,.12);
  border: 1px solid rgba(255,255,255,.16);
  border-radius: 16px;
  font-size: 27px;
}

h1 {
  font-size: clamp(23px, 4vw, 32px);
  line-height: 1.2;
  margin: 0;
  letter-spacing: -.7px;
  color: #fff;
}

.brand p {
  margin: 5px 0 0;
  font-size: 13px;
  color: #d5e2d5;
}

.topbar-bottom {
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 12px;
  margin-top: 23px;
}

.eyebrow {
  text-transform: uppercase;
  font-size: 11px;
  letter-spacing: 1.5px;
  font-weight: 750;
  color: #d2dfd0;
}

.connection {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  border: 1px solid rgba(255,255,255,.2);
  border-radius: 30px;
  padding: 7px 12px;
  color: #e1e9df;
  font-size: 12px;
}

.dot {
  width: 8px;
  height: 8px;
  border-radius: 50%;
  background: #d1b15c;
  flex-shrink: 0;
}

.dot.online { background: #a8c99b; }
.dot.offline { background: #ef9990; }

main { padding: 25px 22px 35px; }

.section-heading {
  display: flex;
  justify-content: space-between;
  align-items: end;
  gap: 12px;
  margin: 7px 0 16px;
}

.section-heading h2 {
  color: var(--forest);
  font-size: 19px;
  letter-spacing: -.3px;
  margin: 0;
}

.section-heading p {
  margin: 4px 0 0;
  font-size: 13px;
  color: var(--muted);
}

.updated {
  font-size: 11px;
  color: var(--muted);
  text-align: right;
}

.sensor-grid {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 16px;
}

.card {
  background: var(--white);
  border: 1px solid var(--border);
  border-radius: 17px;
  padding: 20px;
  min-width: 0;
  box-shadow: var(--shadow);
}

.sensor-card {
  position: relative;
  overflow: hidden;
}

.sensor-card::after {
  content: "";
  position: absolute;
  width: 90px;
  height: 90px;
  border-radius: 50%;
  background: var(--sage);
  right: -35px;
  top: -35px;
  opacity: .65;
}

.sensor-top {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 8px;
  position: relative;
  z-index: 1;
}

.sensor-icon {
  display: grid;
  place-items: center;
  width: 43px;
  height: 43px;
  border-radius: 13px;
  background: #edf2e8;
  font-size: 22px;
}

.sensor-label {
  color: #647266;
  font-size: 13px;
  font-weight: 600;
}

.sensor-value {
  font-size: clamp(27px, 4vw, 36px);
  font-weight: 750;
  letter-spacing: -1.2px;
  color: var(--forest);
  margin-top: 16px;
  line-height: 1.2;
  overflow-wrap: anywhere;
}

.sensor-unit {
  font-size: 15px;
  font-weight: 600;
  letter-spacing: 0;
  color: var(--green);
}

.sensor-note {
  color: var(--muted);
  font-size: 12px;
  margin-top: 8px;
}

.progress {
  height: 6px;
  background: #edf0e9;
  border-radius: 20px;
  overflow: hidden;
  margin-top: 15px;
}

.progress-fill {
  width: 0%;
  height: 100%;
  background: var(--green);
  border-radius: inherit;
  transition: width .4s ease;
}

.panel { margin-top: 20px; }

.panel-title {
  color: var(--forest);
  font-size: 17px;
  margin: 0;
  letter-spacing: -.2px;
}

.panel-subtitle {
  color: var(--muted);
  font-size: 12px;
  margin: 5px 0 0;
}

.status-grid {
  display: grid;
  grid-template-columns: repeat(2, minmax(0, 1fr));
  gap: 12px;
  margin-top: 19px;
}

.status-item {
  background: #f8f9f5;
  border: 1px solid #edf0e8;
  border-radius: 13px;
  padding: 15px;
  min-width: 0;
}

.status-label {
  color: var(--muted);
  font-size: 12px;
}

.status-value {
  display: flex;
  align-items: center;
  gap: 8px;
  color: var(--forest);
  font-weight: 750;
  font-size: 15px;
  margin-top: 8px;
  overflow-wrap: anywhere;
}

.pill {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  border-radius: 30px;
  padding: 5px 10px;
  font-size: 11px;
  font-weight: 750;
  background: var(--sage);
  color: var(--forest);
}

.pill.warning {
  background: var(--amber-bg);
  color: var(--amber);
}

.pill.danger {
  background: var(--red-bg);
  color: var(--red);
}

.notice {
  display: flex;
  align-items: flex-start;
  gap: 11px;
  background: #edf3e9;
  color: var(--forest);
  padding: 15px;
  border-radius: 12px;
  margin-top: 16px;
  font-size: 13px;
}

.notice.warning {
  background: var(--amber-bg);
  color: #795116;
}

.notice.danger {
  background: var(--red-bg);
  color: #873333;
}

.notice-icon { font-size: 18px; }
.notice strong { display: block; margin-bottom: 2px; }
.notice p { margin: 0; }

.control-grid {
  display: grid;
  grid-template-columns: repeat(2, minmax(0, 1fr));
  gap: 18px;
  margin-top: 18px;
}

.control-label {
  font-size: 12px;
  font-weight: 750;
  color: #647266;
  margin-bottom: 10px;
}

.button-row {
  display: flex;
  flex-wrap: wrap;
  gap: 9px;
}

.btn {
  min-height: 43px;
  padding: 10px 15px;
  border-radius: 10px;
  border: 1px solid #dce5d9;
  background: #f5f7f1;
  color: var(--forest);
  font-weight: 700;
  font-size: 13px;
  cursor: pointer;
  transition: background .18s, border-color .18s,
              transform .18s;
}

.btn:hover {
  background: #e7eee2;
  border-color: #bacdb5;
}

.btn:active { transform: scale(.98); }

.btn.active {
  background: var(--forest);
  color: white;
  border-color: var(--forest);
}

.btn-primary {
  background: var(--forest);
  color: white;
  border-color: var(--forest);
}

.btn-primary:hover {
  background: var(--forest-dark);
  border-color: var(--forest-dark);
}

.btn-stop {
  background: #fff5f2;
  border-color: #efd5ce;
  color: #9d4138;
}

.btn-stop:hover { background: #f9e5df; }

.btn:disabled {
  opacity: .55;
  cursor: wait;
}

.safety-note {
  font-size: 12px;
  color: var(--muted);
  margin: 16px 0 0;
  line-height: 1.6;
}

.chart-grid {
  display: grid;
  grid-template-columns: repeat(2, minmax(0, 1fr));
  gap: 16px;
  margin-top: 16px;
}

.chart-card { min-width: 0; }

.chart-header {
  display: flex;
  justify-content: space-between;
  align-items: flex-start;
  gap: 10px;
}

.chart-legend {
  display: flex;
  align-items: center;
  gap: 6px;
  font-size: 11px;
  color: var(--muted);
  white-space: nowrap;
}

.legend-dot {
  width: 8px;
  height: 8px;
  border-radius: 50%;
  background: var(--green);
}

.chart-canvas {
  width: 100%;
  height: auto;
  display: block;
  margin-top: 18px;
}

.chart-empty {
  display: none;
  color: var(--muted);
  font-size: 12px;
  text-align: center;
  padding: 22px 0;
}

.footer {
  border-top: 1px solid var(--border);
  padding: 19px 22px 26px;
  color: var(--muted);
  font-size: 12px;
}

.footer-inner {
  display: flex;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: 8px;
}

.footer strong { color: var(--forest); }

@media (max-width: 700px) {
  .topbar { padding: 22px 17px; }
  main { padding: 20px 15px 28px; }
  .sensor-grid { grid-template-columns: 1fr; gap: 12px; }
  .sensor-card {
    display: grid;
    grid-template-columns: 1fr auto;
    align-items: center;
    gap: 0 12px;
  }
  .sensor-top { grid-column: 1 / -1; }
  .sensor-value { margin-top: 12px; }
  .sensor-note { margin-top: 4px; }
  .sensor-card .progress { grid-column: 1 / -1; }
  .status-grid { grid-template-columns: 1fr; gap: 9px; }
  .status-item {
    display: flex;
    justify-content: space-between;
    align-items: center;
    gap: 12px;
  }
  .status-value { margin-top: 0; }
  .control-grid, .chart-grid { grid-template-columns: 1fr; }
  .card { padding: 17px; }
  .updated { font-size: 10px; }
}

@media (prefers-reduced-motion: reduce) {
  *, *::before, *::after {
    transition: none !important;
    scroll-behavior: auto !important;
  }
}
</style>
</head>

<body>

<header class="topbar">
  <div class="topbar-inner">
    <div class="brand">
      <div class="brand-icon">🌿</div>
      <div>
        <h1>Smart Irrigation</h1>
        <p>Intelligent plant care &amp; water management</p>
      </div>
    </div>

    <div class="topbar-bottom">
      <span class="eyebrow">Plant monitoring dashboard</span>
      <span class="connection">
        <span class="dot" id="connectionDot"></span>
        <span id="connectionText">Connecting to ESP32...</span>
      </span>
    </div>
  </div>
</header>

<main>
  <div class="section-heading">
    <div>
      <h2>Plant health overview</h2>
      <p>Monitor your plant's environment in real time.</p>
    </div>
    <div class="updated">
      Last update<br>
      <strong id="lastUpdated">Waiting for data</strong>
    </div>
  </div>

  <section class="sensor-grid">
    <article class="card sensor-card">
      <div class="sensor-top">
        <span class="sensor-label">Soil moisture</span>
        <span class="sensor-icon">🌱</span>
      </div>
      <div class="sensor-value"><span id="soil">--</span><span class="sensor-unit" id="soilUnit">%</span></div>
      <div class="sensor-note" id="soilNote">Waiting for sensor data</div>
      <div class="progress">
        <div class="progress-fill" id="soilProgress"></div>
      </div>
    </article>

    <article class="card sensor-card">
      <div class="sensor-top">
        <span class="sensor-label">Temperature</span>
        <span class="sensor-icon">🌡️</span>
      </div>
      <div class="sensor-value"><span id="temp">--</span><span class="sensor-unit" id="tempUnit">°C</span></div>
      <div class="sensor-note">Ambient temperature</div>
    </article>

    <article class="card sensor-card">
      <div class="sensor-top">
        <span class="sensor-label">Air humidity</span>
        <span class="sensor-icon">💧</span>
      </div>
      <div class="sensor-value"><span id="hum">--</span><span class="sensor-unit" id="humUnit">%</span></div>
      <div class="sensor-note">Moisture in the surrounding air</div>
    </article>
  </section>

  <section class="card panel">
    <h3 class="panel-title">System status</h3>
    <p class="panel-subtitle">Current irrigation conditions</p>

    <div class="status-grid">
      <div class="status-item">
        <span class="status-label">Water pump</span>
        <span class="status-value"><span class="pill" id="pump">Checking</span></span>
      </div>
      <div class="status-item">
        <span class="status-label">Operating mode</span>
        <span class="status-value"><span class="pill" id="mode">Checking</span></span>
      </div>
    </div>

    <div class="notice" id="systemNotice" role="status" aria-live="polite">
      <span class="notice-icon" id="noticeIcon">🌿</span>
      <div>
        <strong id="messageTitle">Connecting to your system</strong>
        <p id="message">Waiting for the first sensor reading.</p>
      </div>
    </div>
  </section>

  <section class="card panel">
    <h3 class="panel-title">Irrigation controls</h3>
    <p class="panel-subtitle">Choose how your plant receives water.</p>

    <div class="control-grid">
      <div>
        <div class="control-label">OPERATING MODE</div>
        <div class="button-row">
          <button class="btn active" id="autoBtn"
                  onclick="control('mode','auto')">↻ Automatic</button>
          <button class="btn" id="manualBtn"
                  onclick="control('mode','manual')">☞ Manual</button>
        </div>
      </div>

      <div>
        <div class="control-label">WATER PUMP</div>
        <div class="button-row">
          <button class="btn btn-primary" id="pumpOnBtn"
                  onclick="control('pump','on')">▶ Pump ON</button>
          <button class="btn btn-stop" id="pumpOffBtn"
                  onclick="control('pump','off')">■ Pump OFF</button>
        </div>
      </div>
    </div>

    <p class="safety-note">
      The pump automatically stops after its maximum running time
      as a safety precaution.
    </p>
  </section>

  <div class="section-heading" style="margin-top:28px">
    <div>
      <h2>Sensor history</h2>
      <p>Recent readings collected while this dashboard is open.</p>
    </div>
  </div>

  <section class="chart-grid">
    <article class="card chart-card">
      <div class="chart-header">
        <div>
          <h3 class="panel-title">Soil moisture</h3>
          <p class="panel-subtitle">Moisture level over time</p>
        </div>
        <span class="chart-legend"><span class="legend-dot"></span> Moisture</span>
      </div>
      <canvas id="soilChart" class="chart-canvas" width="720" height="270"
              role="img" aria-label="Soil moisture history chart"></canvas>
      <div class="chart-empty" id="soilEmpty">Waiting for readings...</div>
    </article>

    <article class="card chart-card">
      <div class="chart-header">
        <div>
          <h3 class="panel-title">Temperature</h3>
          <p class="panel-subtitle">Ambient temperature over time</p>
        </div>
        <span class="chart-legend"><span class="legend-dot" style="background:#b87836"></span> °C</span>
      </div>
      <canvas id="tempChart" class="chart-canvas" width="720" height="270"
              role="img" aria-label="Temperature history chart"></canvas>
      <div class="chart-empty" id="tempEmpty">Waiting for readings...</div>
    </article>

    <article class="card chart-card">
      <div class="chart-header">
        <div>
          <h3 class="panel-title">Air humidity</h3>
          <p class="panel-subtitle">Relative humidity over time</p>
        </div>
        <span class="chart-legend"><span class="legend-dot" style="background:#6689a0"></span> % RH</span>
      </div>
      <canvas id="humChart" class="chart-canvas" width="720" height="270"
              role="img" aria-label="Air humidity history chart"></canvas>
      <div class="chart-empty" id="humEmpty">Waiting for readings...</div>
    </article>
  </section>
</main>

<footer class="footer">
  <div class="footer-inner">
    <span><strong>🌿 Smart Irrigation</strong> · Plant care made smarter</span>
    <span>ESP32 local monitoring system</span>
  </div>
</footer>

<script>
const history = {
  soil: [],
  temp: [],
  hum: []
};

const MAX_POINTS = 60;
let connected = false;
let lastData = null;
let requestInProgress = false;

const chartSettings = {
  soil: { id: 'soilChart', max: 100, color: '#477653', fill: '#e5eddf',
          label: 'Moisture (%)', empty: 'soilEmpty' },
  temp: { id: 'tempChart', max: 40, color: '#b87836', fill: '#f4e7d5',
          label: 'Temperature (°C)', empty: 'tempEmpty' },
  hum: { id: 'humChart', max: 100, color: '#6689a0', fill: '#e2ebf0',
         label: 'Humidity (%)', empty: 'humEmpty' }
};

function setText(id, value) {
  document.getElementById(id).textContent = value;
}

function setPill(id, text, type) {
  const el = document.getElementById(id);
  el.textContent = text;
  el.className = 'pill' + (type ? ' ' + type : '');
}

function setConnection(isOnline) {
  connected = isOnline;
  document.getElementById('connectionDot').className =
    'dot ' + (isOnline ? 'online' : 'offline');
  setText('connectionText', isOnline ? 'ESP32 connected' : 'ESP32 offline');
}

function updateStatus(d) {
  setPill('pump', d.pump ? 'RUNNING' : 'STOPPED',
          d.pump ? '' : '');

  setPill('mode', d.auto ? 'AUTOMATIC' : 'MANUAL', '');

  const notice = document.getElementById('systemNotice');
  notice.className = 'notice';

  let title = 'System operating normally';
  let message = 'Your irrigation system is monitoring the plant.';
  let icon = '🌿';

  if (d.timeout) {
    notice.classList.add('danger');
    title = 'Pump safety lock is active';
    message = 'The pump timeout protection has been triggered.';
    icon = '🛡️';
  } else if (d.pump) {
    title = 'Watering in progress';
    message = 'The water pump is currently running.';
    icon = '💧';
  } else if (!d.dhtValid) {
    title = 'Temperature or humidity unavailable';
    message = 'Check the environmental sensor and its connections.';
    icon = '⚠️';
    notice.classList.add('warning');
  }

  setText('messageTitle', title);
  setText('message', message);
  setText('noticeIcon', icon);

  document.getElementById('autoBtn').classList.toggle('active', !!d.auto);
  document.getElementById('manualBtn').classList.toggle('active', !d.auto);
  document.getElementById('pumpOnBtn').classList.toggle('active', !!d.pump);
  document.getElementById('pumpOffBtn').classList.toggle('active', !d.pump);
}

function addPoint(key, value, time) {
  const number = Number(value);
  if (!Number.isFinite(number)) return;

  history[key].push({ time, value: number });

  if (history[key].length > MAX_POINTS) {
    history[key].shift();
  }
}

function drawChart(key) {
  const settings = chartSettings[key];
  const canvas = document.getElementById(settings.id);
  const ctx = canvas.getContext('2d');
  const values = history[key];

  const w = canvas.width;
  const h = canvas.height;
  const left = 48, right = 16, top = 24, bottom = 38;
  const plotW = w - left - right;
  const plotH = h - top - bottom;

  ctx.clearRect(0, 0, w, h);

  document.getElementById(settings.empty).style.display =
    values.length < 1 ? 'block' : 'none';
  canvas.style.display = values.length < 1 ? 'none' : 'block';

  if (!values.length) return;

  let maxValue = settings.max;

  if (key === 'temp') {
    const highest = Math.max(...values.map(p => p.value));
    maxValue = Math.max(40, Math.ceil((highest + 2) / 5) * 5);
  }

  const x = i => left + (values.length === 1 ? plotW / 2 :
    i * plotW / (Math.max(values.length - 1, 1)));

  const y = value => top + plotH *
    (1 - Math.max(0, Math.min(value, maxValue)) / maxValue);

  ctx.font = '16px Arial';
  ctx.lineWidth = 1;

  for (let i = 0; i <= 4; i++) {
    const val = maxValue * (4 - i) / 4;
    const yy = top + plotH * i / 4;

    ctx.beginPath();
    ctx.strokeStyle = '#e9ede6';
    ctx.moveTo(left, yy);
    ctx.lineTo(w - right, yy);
    ctx.stroke();

    ctx.fillStyle = '#788478';
    ctx.textAlign = 'right';
    ctx.textBaseline = 'middle';
    ctx.fillText(Number(val.toFixed(1)).toString(), left - 10, yy);
  }

  ctx.fillStyle = '#788478';
  ctx.font = '13px Arial';
  ctx.textBaseline = 'top';
  ctx.textAlign = 'center';

  const indices = [...new Set([
    0,
    Math.floor((values.length - 1) / 2),
    values.length - 1
  ])];

  indices.forEach(i => {
    const label = values[i].time;
    ctx.fillText(label, x(i), h - 23);
  });

  if (values.length === 1) {
    ctx.beginPath();
    ctx.fillStyle = settings.color;
    ctx.arc(x(0), y(values[0].value), 5, 0, Math.PI * 2);
    ctx.fill();
    return;
  }

  ctx.beginPath();
  ctx.moveTo(x(0), y(values[0].value));

  values.forEach((point, i) => {
    if (i > 0) ctx.lineTo(x(i), y(point.value));
  });

  ctx.lineTo(x(values.length - 1), top + plotH);
  ctx.lineTo(x(0), top + plotH);
  ctx.closePath();

  ctx.globalAlpha = 0.8;
  ctx.fillStyle = settings.fill;
  ctx.fill();
  ctx.globalAlpha = 1;

  ctx.beginPath();
  values.forEach((point, i) => {
    if (i === 0) ctx.moveTo(x(i), y(point.value));
    else ctx.lineTo(x(i), y(point.value));
  });

  ctx.strokeStyle = settings.color;
  ctx.lineWidth = 3;
  ctx.lineJoin = 'round';
  ctx.lineCap = 'round';
  ctx.stroke();

  const last = values[values.length - 1];
  ctx.beginPath();
  ctx.arc(x(values.length - 1), y(last.value), 5, 0, Math.PI * 2);
  ctx.fillStyle = '#ffffff';
  ctx.fill();
  ctx.lineWidth = 3;
  ctx.strokeStyle = settings.color;
  ctx.stroke();
}

function drawAllCharts() {
  Object.keys(chartSettings).forEach(drawChart);
}

async function refreshData() {
  if (requestInProgress) return;
  requestInProgress = true;

  try {
    const response = await fetch('/data', { cache: 'no-store' });
    if (!response.ok) throw new Error('HTTP ' + response.status);

    const d = await response.json();
    lastData = d;
    setConnection(true);

    const now = new Date();
    const time = now.toLocaleTimeString([], {
      hour: '2-digit',
      minute: '2-digit',
      second: '2-digit'
    });

    const soil = Number(d.soil);
    const soilValid = Number.isFinite(soil);

    setText('soil', soilValid ? soil : '--');
    setText('soilUnit', soilValid ? '%' : '');
    setText('soilNote', !soilValid ? 'Sensor reading unavailable' :
      soil < 30 ? 'Soil may need watering' :
      soil < 70 ? 'Moderate soil moisture' : 'High soil moisture');

    document.getElementById('soilProgress').style.width =
      soilValid ? Math.max(0, Math.min(100, soil)) + '%' : '0%';

    const dhtValid = !!d.dhtValid;
    setText('temp', dhtValid && Number.isFinite(Number(d.temp))
      ? Number(d.temp).toFixed(1) : '--');
    setText('hum', dhtValid && Number.isFinite(Number(d.hum))
      ? Number(d.hum).toFixed(1) : '--');

    setText('lastUpdated', time);
    updateStatus(d);

    if (soilValid) addPoint('soil', soil, time);
    if (dhtValid) {
      addPoint('temp', d.temp, time);
      addPoint('hum', d.hum, time);
    }

    drawAllCharts();
  } catch (error) {
    setConnection(false);
    const notice = document.getElementById('systemNotice');
    notice.className = 'notice danger';
    setText('noticeIcon', '⚠️');
    setText('messageTitle', 'Connection lost');
    setText('message', 'Cannot retrieve readings from the ESP32. Check your local connection.');
  } finally {
    requestInProgress = false;
  }
}

async function control(name, value) {
  const buttons = [
    document.getElementById('autoBtn'),
    document.getElementById('manualBtn'),
    document.getElementById('pumpOnBtn'),
    document.getElementById('pumpOffBtn')
  ];

  buttons.forEach(button => button.disabled = true);

  try {
    const response = await fetch(
      '/control?' + encodeURIComponent(name) + '=' + encodeURIComponent(value),
      { cache: 'no-store' }
    );

    if (!response.ok) throw new Error('Command failed');

    await refreshData();
  } catch (error) {
    alert('Could not send the command to the ESP32. Check the connection.');
  } finally {
    buttons.forEach(button => button.disabled = false);
  }
}

refreshData();
setInterval(refreshData, 3000);
</script>

</body>
</html>
)rawliteral";


/*
ESP32 Data Communication

The ESP32 converts sensor readings and system states into JSON format.
The web dashboard receives this information through the "/data" endpoint.
*/

void sendData() {
  String json = "{";

  json += "\"soil\":" + String(soilPercent) + ",";
  json += "\"temp\":" + String(temperature, 1) + ",";
  json += "\"hum\":" + String(humidity, 1) + ",";
  json += "\"dhtValid\":";
  json += dhtValid ? "true" : "false";
  json += ",\"pump\":";
  json += pumpOn ? "true" : "false";
  json += ",\"auto\":";
  json += autoMode ? "true" : "false";
  json += ",\"timeout\":";
  json += pumpTimedOut ? "true" : "false";

  json += "}";

  server.send(200, "application/json", json);
}

/*
Processing User Commands

Receives commands from the web dashboard.
Updates the operating mode and manual pump request before applying the pump control and LED indicator functions.
*/

void controlSystem() {
  if (server.hasArg("mode")) {
    String mode = server.arg("mode");

    if (mode == "auto") {
      autoMode = true;
      manualPumpRequest = false;
    }

    if (mode == "manual") {
      autoMode = false;
      manualPumpRequest = false;
    }
  }

  if (server.hasArg("pump")) {
    String command = server.arg("pump");

    autoMode = false;

    if (command == "on") {
      manualPumpRequest = true;
    }

    if (command == "off") {
      manualPumpRequest = false;
    }
  }

  controlPump();
  updateLEDs();

  server.send(200, "text/plain", "Command received");
}

/*
System Initialization

Initializes the ESP32, GPIO pins, OLED display, DHT11 sensor and Wi-Fi access point.
Configures the web server routes and starts the server to make the dashboard accessible.
*/

void setup() {
  Serial.begin(115200);

  pinMode(SoilPIN, INPUT);

  pinMode(RelayPIN, OUTPUT);
  digitalWrite(RelayPIN, RELAY_OFF);

  pinMode(REDLED, OUTPUT);
  pinMode(GreenLED, OUTPUT);
  pinMode(YellowLED, OUTPUT);
  pinMode(BlueLED, OUTPUT);
  pinMode(BuzzerPIN, OUTPUT);

  digitalWrite(REDLED, LOW);
  digitalWrite(GreenLED, LOW);
  digitalWrite(YellowLED, LOW);
  digitalWrite(BlueLED, LOW);
  digitalWrite(BuzzerPIN, LOW);

  Wire.begin(21, 22);

  if (!oled.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED initialization failed!");
  } else {
    oledReady = true;
    Serial.println("OLED initialized successfully!");
  }

  dht.begin();

  WiFi.mode(WIFI_AP);
  bool wifiStarted = WiFi.softAP(WIFI_NAME, WIFI_PASSWORD);

  if (wifiStarted) {
    Serial.println("Wi-Fi network started.");
    Serial.print("Dashboard address: http://");
    Serial.println(WiFi.softAPIP());
  } else {
    Serial.println("Wi-Fi startup failed.");
  }

  server.on("/", HTTP_GET, []() {
    server.send_P(200, "text/html", webpage);
  });

  server.on("/data", HTTP_GET, sendData);
  server.on("/control", HTTP_GET, controlSystem);

  server.begin();

  Serial.println("Web server started.");
}

/*
Continuous System Operation

The main loop continuously:
• Handles incoming web requests.
• Reads sensor data every 2 seconds.
• Controls the water pump.
• Updates LED indicators.
• Refreshes the OLED display.

This keeps the entire irrigation system operating continuously.
*/

void loop() {
  server.handleClient();

  if (millis() - lastSensorRead >= SENSOR_INTERVAL) {
    lastSensorRead = millis();
    readSensors();
  }

  controlPump();
  updateLEDs();
  updateOLED();
}
