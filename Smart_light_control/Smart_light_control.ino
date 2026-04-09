#define BLYNK_TEMPLATE_ID "YourTemplateID"
#define BLYNK_TEMPLATE_NAME "ledcontrol"
#define BLYNK_AUTH_TOKEN "YourAuthToken"

#include <ESP8266WiFi.h>          // Changed from <WiFi.h>
#include <BlynkSimpleEsp8266.h>   // Changed from <BlynkSimpleEsp32.h>

char ssid[] = "Ghost";
char pass[] = "12345678";

// NodeMCU GPIO pin numbers
#define LED1_PIN 2   // D4 on NodeMCU
#define LED2_PIN 4   // D2 on NodeMCU
#define LED3_PIN 5   // D1 on NodeMCU

// --- LED 1 controlled by Button on V0 ---
BLYNK_WRITE(V0) {
  digitalWrite(LED1_PIN, param.asInt());
}

// --- LED 2 controlled by Button on V1 ---
BLYNK_WRITE(V1) {
  digitalWrite(LED2_PIN, param.asInt());
}

// --- LED 3 controlled by Button on V2 ---
BLYNK_WRITE(V2) {
  digitalWrite(LED3_PIN, param.asInt());
}

void setup() {
  Serial.begin(115200);

  pinMode(LED1_PIN, OUTPUT);
  pinMode(LED2_PIN, OUTPUT);
  pinMode(LED3_PIN, OUTPUT);

  // Ensure all LEDs OFF at startup
  // NOTE: GPIO2 (D4) is HIGH at boot on ESP8266 — so LED1 may flicker briefly
  digitalWrite(LED1_PIN, HIGH);  // HIGH = OFF for GPIO2 (active LOW)
  digitalWrite(LED2_PIN, LOW);
  digitalWrite(LED3_PIN, LOW);

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);
}

void loop() {
  Blynk.run();
}