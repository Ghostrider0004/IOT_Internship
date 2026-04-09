#define BLYNK_TEMPLATE_ID   "YourTemplateID"
#define BLYNK_TEMPLATE_NAME "home automation"
#define BLYNK_AUTH_TOKEN    "YourAuthToken"

#include <ESP8266WiFi.h>
#include <BlynkSimpleEsp8266.h>

// ─── WiFi credentials ─────────────────────────────────
const char* ssid     = "YourWiFiName";
const char* password = "YourWiFiPassword";

// ─── Pin definitions ──────────────────────────────────
#define LIGHT1_PIN  5    // D1
#define LIGHT2_PIN  4    // D2
#define LIGHT3_PIN  14   // D5
#define FAN_PIN     12   // D6

// ─── Relay logic: LOW = ON, HIGH = OFF (active-low relay) ─
#define RELAY_ON   LOW
#define RELAY_OFF  HIGH

// ─── State tracking ───────────────────────────────────
bool light1State = false;
bool light2State = false;
bool light3State = false;
bool fanState    = false;
int  fanSpeed    = 255;   // PWM 0-255

BlynkTimer timer;

// ─────────────────────────────────────────────────────
// Blynk virtual pin handlers
// ─────────────────────────────────────────────────────

// Light 1 — V0
BLYNK_WRITE(V0) {
  light1State = param.asInt();
  digitalWrite(LIGHT1_PIN, light1State ? RELAY_ON : RELAY_OFF);
  Serial.print("Light 1: "); Serial.println(light1State ? "ON" : "OFF");
}

// Light 2 — V1
BLYNK_WRITE(V1) {
  light2State = param.asInt();
  digitalWrite(LIGHT2_PIN, light2State ? RELAY_ON : RELAY_OFF);
  Serial.print("Light 2: "); Serial.println(light2State ? "ON" : "OFF");
}

// Light 3 — V2
BLYNK_WRITE(V2) {
  light3State = param.asInt();
  digitalWrite(LIGHT3_PIN, light3State ? RELAY_ON : RELAY_OFF);
  Serial.print("Light 3: "); Serial.println(light3State ? "ON" : "OFF");
}

// Fan ON/OFF — V3
BLYNK_WRITE(V3) {
  fanState = param.asInt();
  if (fanState) {
    analogWrite(FAN_PIN, fanSpeed);  // PWM for speed control
    Serial.print("Fan ON at speed: "); Serial.println(fanSpeed);
  } else {
    analogWrite(FAN_PIN, 0);
    Serial.println("Fan OFF");
  }
}

// Fan speed slider — V4 (0 to 255)
BLYNK_WRITE(V4) {
  fanSpeed = param.asInt();
  if (fanState) {
    analogWrite(FAN_PIN, fanSpeed);
    Serial.print("Fan speed changed: "); Serial.println(fanSpeed);
  }
}

// ─── Send system status to Blynk LED widget (V5) ─────
void sendStatus() {
  bool anyOn = light1State || light2State || light3State || fanState;
  Blynk.virtualWrite(V5, anyOn ? 255 : 0);
}

// ─── Sync all pin states when app reconnects ─────────
BLYNK_CONNECTED() {
  Blynk.syncAll();
  Serial.println("Blynk connected & synced.");
}

// ─────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);

  // Set relay pins as output and default OFF
  pinMode(LIGHT1_PIN, OUTPUT);
  pinMode(LIGHT2_PIN, OUTPUT);
  pinMode(LIGHT3_PIN, OUTPUT);
  pinMode(FAN_PIN,    OUTPUT);

  digitalWrite(LIGHT1_PIN, RELAY_OFF);
  digitalWrite(LIGHT2_PIN, RELAY_OFF);
  digitalWrite(LIGHT3_PIN, RELAY_OFF);
  analogWrite(FAN_PIN, 0);

  Serial.println("\n--- Home Automation System ---");
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, password);

  // Send status every 5 seconds
  timer.setInterval(5000L, sendStatus);
}

// ─────────────────────────────────────────────────────
void loop() {
  Blynk.run();
  timer.run();
}