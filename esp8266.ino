/*
  ============================================================
  IoT Water Leak Detection System - ESP8266 (NodeMCU)
  ============================================================
  Hardware:
    - Flow Sensor 1  → D5 (GPIO14)
    - Flow Sensor 2  → D6 (GPIO12)
    - Water Level    → A0
    - Relay 1 (Main) → D0 (GPIO16)
    - Relay 2 (Bkup) → D3 (GPIO0)
    - Buzzer         → D7 (GPIO13)
  ============================================================
*/

#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>

// ─── CONFIGURE THESE ───────────────────────────────────────
const char* WIFI_SSID     = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const char* SERVER_IP     = "192.168.1.100";   // Your PC's local IP
const int   SERVER_PORT   = 3000;
// ───────────────────────────────────────────────────────────

// Pin definitions
#define FLOW1_PIN   D5   // GPIO14
#define FLOW2_PIN   D6   // GPIO12
#define LEVEL_PIN   A0
#define RELAY1_PIN  D0   // GPIO16 - Main valve
#define RELAY2_PIN  D3   // GPIO0  - Backup valve
#define BUZZER_PIN  D7   // GPIO13

// Leak detection threshold (pulses per 2-second window)
#define LEAK_THRESHOLD 10

// Relay logic (LOW = ON for most relay modules)
#define RELAY_ON  LOW
#define RELAY_OFF HIGH

// ── Volatile pulse counters (updated in ISR) ───────────────
volatile unsigned long pulse1Count = 0;
volatile unsigned long pulse2Count = 0;

void IRAM_ATTR flow1ISR() { pulse1Count++; }
void IRAM_ATTR flow2ISR() { pulse2Count++; }

// ── Timing ─────────────────────────────────────────────────
unsigned long lastSendTime = 0;
const unsigned long SEND_INTERVAL = 2000; // ms

// ── System state ───────────────────────────────────────────
bool leakDetected  = false;
bool relaysTripped = false;

// ── WiFi & HTTP client ─────────────────────────────────────
WiFiClient wifiClient;
HTTPClient http;

// ───────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  Serial.println("\n[BOOT] Water Leak Detection System");

  // Output pins
  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  // Safe defaults — valves OPEN, buzzer OFF
  digitalWrite(RELAY1_PIN, RELAY_OFF);
  digitalWrite(RELAY2_PIN, RELAY_OFF);
  digitalWrite(BUZZER_PIN, LOW);

  // Flow sensor pins with pull-up
  pinMode(FLOW1_PIN, INPUT_PULLUP);
  pinMode(FLOW2_PIN, INPUT_PULLUP);

  // Attach interrupts on RISING edge
  attachInterrupt(digitalPinToInterrupt(FLOW1_PIN), flow1ISR, RISING);
  attachInterrupt(digitalPinToInterrupt(FLOW2_PIN), flow2ISR, RISING);

  connectWiFi();
}

// ───────────────────────────────────────────────────────────
void loop() {
  // Reconnect WiFi if dropped
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[WIFI] Reconnecting...");
    connectWiFi();
  }

  if (millis() - lastSendTime >= SEND_INTERVAL) {
    lastSendTime = millis();

    // Snapshot & reset counters atomically
    noInterrupts();
    unsigned long f1 = pulse1Count;
    unsigned long f2 = pulse2Count;
    pulse1Count = 0;
    pulse2Count = 0;
    interrupts();

    // Read water level (0–1023)
    int waterLevel = analogRead(LEVEL_PIN);

    // Leak detection: significant difference between sensors
    long diff = abs((long)f1 - (long)f2);
    leakDetected = (diff > LEAK_THRESHOLD);

    // Act on leak
    if (leakDetected && !relaysTripped) {
      triggerLeakResponse();
    } else if (!leakDetected && relaysTripped) {
      // Auto-reset when flow normalises
      resetSystem();
    }

    // Send data to server
    sendData(f1, f2, waterLevel, leakDetected);

    // Debug output
    Serial.printf("[DATA] F1=%lu F2=%lu Diff=%ld Level=%d Leak=%s\n",
                  f1, f2, diff, waterLevel,
                  leakDetected ? "YES" : "NO");
  }
}

// ───────────────────────────────────────────────────────────
void triggerLeakResponse() {
  relaysTripped = true;
  Serial.println("[LEAK] DETECTED — closing valves, sounding alarm");
  digitalWrite(RELAY1_PIN, RELAY_ON);   // Close main valve
  digitalWrite(RELAY2_PIN, RELAY_ON);   // Close backup valve
  tone(BUZZER_PIN, 2000);               // 2 kHz alarm
}

void resetSystem() {
  relaysTripped = false;
  Serial.println("[SYSTEM] Flow normal — reopening valves");
  digitalWrite(RELAY1_PIN, RELAY_OFF);
  digitalWrite(RELAY2_PIN, RELAY_OFF);
  noTone(BUZZER_PIN);
}

// ───────────────────────────────────────────────────────────
void sendData(unsigned long f1, unsigned long f2,
              int level, bool leak) {

  String url = "http://" + String(SERVER_IP) + ":" +
               String(SERVER_PORT) + "/data";

  String body = "{";
  body += "\"flow1\":"  + String(f1)    + ",";
  body += "\"flow2\":"  + String(f2)    + ",";
  body += "\"level\":"  + String(level) + ",";
  body += "\"leak\":"   + (leak ? "true" : "false");
  body += "}";

  http.begin(wifiClient, url);
  http.addHeader("Content-Type", "application/json");

  int code = http.POST(body);
  if (code > 0) {
    Serial.printf("[HTTP] POST %d\n", code);
  } else {
    Serial.printf("[HTTP] Error: %s\n", http.errorToString(code).c_str());
  }
  http.end();
}

// ───────────────────────────────────────────────────────────
void connectWiFi() {
  Serial.printf("[WIFI] Connecting to %s", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 30) {
    delay(500);
    Serial.print(".");
    tries++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n[WIFI] Connected! IP: " + WiFi.localIP().toString());
  } else {
    Serial.println("\n[WIFI] Failed — will retry in next loop");
  }
}
