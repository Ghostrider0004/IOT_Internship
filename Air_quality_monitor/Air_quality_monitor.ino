#include <ESP8266WiFi.h>
#include <DHT.h>
#include "ThingSpeak.h"

// ─── WiFi credentials ───────────────────────────────
const char* ssid     = "YourWiFiName";
const char* password = "YourWiFiPassword";

// ─── ThingSpeak credentials ──────────────────────────
unsigned long channelID  = 0000000;       // your Channel ID
const char*   writeAPIKey = "XXXXXXXXXXXXXXXX"; // your Write API Key

// ─── Pin definitions ─────────────────────────────────
#define DHTPIN    2        // D4 = GPIO2
#define DHTTYPE   DHT11
#define MQ135PIN  A0

// ─── Objects ─────────────────────────────────────────
DHT dht(DHTPIN, DHTTYPE);
WiFiClient client;

// ─── Thresholds for serial alerts ────────────────────
#define AQ_WARN    400     // ppm above this = poor air
#define AQ_DANGER  700     // ppm above this = dangerous
#define TEMP_WARN   35     // °C above this = too hot

// ─── Upload interval (ThingSpeak free = min 15 sec) ──
#define UPLOAD_INTERVAL 20000   // 20 seconds

unsigned long lastUpload = 0;

// ─────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  dht.begin();

  Serial.println("\n--- Air Quality Monitor ---");
  Serial.print("Connecting to WiFi");

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());

  ThingSpeak.begin(client);

  // Warm up MQ135 sensor (needs ~2 min for accurate readings)
  Serial.println("Warming up MQ135 sensor (30s)...");
  delay(30000);
  Serial.println("Ready!");
}

// ─────────────────────────────────────────────────────
void loop() {
  unsigned long now = millis();

  if (now - lastUpload >= UPLOAD_INTERVAL) {
    lastUpload = now;

    // ── Read sensors ──────────────────────────────────
    int   airQuality = analogRead(MQ135PIN);  // 0-1023
    float ppm        = map(airQuality, 0, 1023, 0, 1000); // rough ppm estimate
    float temperature = dht.readTemperature();
    float humidity    = dht.readHumidity();

    // ── Validate DHT reading ──────────────────────────
    if (isnan(temperature) || isnan(humidity)) {
      Serial.println("[ERROR] DHT11 read failed. Skipping upload.");
      return;
    }

    // ── Print to Serial Monitor ───────────────────────
    Serial.println("─────────────────────────────");
    Serial.print("Air Quality : "); Serial.print(ppm);    Serial.println(" ppm");
    Serial.print("Temperature : "); Serial.print(temperature); Serial.println(" °C");
    Serial.print("Humidity    : "); Serial.print(humidity);    Serial.println(" %");

    // ── Air quality alert ─────────────────────────────
    if (ppm >= AQ_DANGER) {
      Serial.println("[ALERT] DANGEROUS air quality!");
    } else if (ppm >= AQ_WARN) {
      Serial.println("[WARN]  Poor air quality.");
    } else {
      Serial.println("[OK]    Air quality is good.");
    }

    if (temperature >= TEMP_WARN) {
      Serial.println("[WARN]  High temperature!");
    }

    // ── Upload to ThingSpeak ──────────────────────────
    ThingSpeak.setField(1, (float)ppm);
    ThingSpeak.setField(2, temperature);
    ThingSpeak.setField(3, humidity);

    int result = ThingSpeak.writeFields(channelID, writeAPIKey);

    if (result == 200) {
      Serial.println("[ThingSpeak] Upload successful.");
    } else {
      Serial.print("[ThingSpeak] Upload failed. Error: ");
      Serial.println(result);
    }
  }
}