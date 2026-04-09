// Libraries to install
// ESP32 board package by Espressif (Board Manager)
// UniversalTelegramBot by Brian Lough
// ArduinoJson by Benoit Blanchon

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include "esp_camera.h"
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

// ─── WiFi credentials ─────────────────────────────────
const char* ssid     = "YourWiFiName";
const char* password = "YourWiFiPassword";

// ─── Telegram credentials ─────────────────────────────
#define BOT_TOKEN  "1234567890:ABCDefghIJKlmnoPQRstuvWXyz"  // from BotFather
#define CHAT_ID    "123456789"                               // your chat ID

// ─── Pin definitions ──────────────────────────────────
#define PIR_PIN    13
#define BUZZER_PIN 12
#define LED_PIN    2

// ─── Camera pin map (AI-Thinker ESP32-CAM) ────────────
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// ─── Timing ───────────────────────────────────────────
#define ALARM_DURATION    3000   // buzzer/LED on for 3 sec
#define COOLDOWN_PERIOD  30000   // wait 30 sec before next alert

WiFiClientSecure secured_client;
UniversalTelegramBot bot(BOT_TOKEN, secured_client);

bool motionDetected   = false;
unsigned long lastAlert = 0;

// ─────────────────────────────────────────────────────
// Camera initialisation
// ─────────────────────────────────────────────────────
bool initCamera() {
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0       = Y2_GPIO_NUM;
  config.pin_d1       = Y3_GPIO_NUM;
  config.pin_d2       = Y4_GPIO_NUM;
  config.pin_d3       = Y5_GPIO_NUM;
  config.pin_d4       = Y6_GPIO_NUM;
  config.pin_d5       = Y7_GPIO_NUM;
  config.pin_d6       = Y8_GPIO_NUM;
  config.pin_d7       = Y9_GPIO_NUM;
  config.pin_xclk     = XCLK_GPIO_NUM;
  config.pin_pclk     = PCLK_GPIO_NUM;
  config.pin_vsync    = VSYNC_GPIO_NUM;
  config.pin_href     = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn     = PWDN_GPIO_NUM;
  config.pin_reset    = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  // Higher quality if PSRAM available
  if (psramFound()) {
    config.frame_size   = FRAMESIZE_VGA;   // 640x480
    config.jpeg_quality = 10;              // 0-63, lower = better
    config.fb_count     = 2;
  } else {
    config.frame_size   = FRAMESIZE_QVGA;  // 320x240
    config.jpeg_quality = 12;
    config.fb_count     = 1;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("[ERROR] Camera init failed: 0x%x\n", err);
    return false;
  }

  // Adjust image settings
  sensor_t* s = esp_camera_sensor_get();
  s->set_brightness(s, 1);    // -2 to 2
  s->set_contrast(s, 1);      // -2 to 2
  s->set_saturation(s, 0);    // -2 to 2
  s->set_whitebal(s, 1);      // auto white balance
  s->set_exposure_ctrl(s, 1); // auto exposure

  Serial.println("[OK] Camera initialised.");
  return true;
}

// ─────────────────────────────────────────────────────
// Capture photo and send via Telegram
// ─────────────────────────────────────────────────────
void captureAndSend() {
  Serial.println("Capturing photo...");

  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("[ERROR] Camera capture failed.");
    bot.sendMessage(CHAT_ID, "Motion detected! (Camera capture failed)", "");
    return;
  }

  Serial.printf("Photo captured: %d bytes\n", fb->len);

  bot.sendMessage(CHAT_ID, "Motion detected! Sending photo...", "");

  // Build multipart HTTP POST manually to Telegram
  String url = "https://api.telegram.org/bot" + String(BOT_TOKEN) + "/sendPhoto";

  WiFiClientSecure http_client;
  http_client.setInsecure();

  if (!http_client.connect("api.telegram.org", 443)) {
    Serial.println("[ERROR] Failed to connect to Telegram.");
    esp_camera_fb_return(fb);
    return;
  }

  String boundary = "ESP32CAMBoundary";
  String head = "--" + boundary + "\r\n"
                "Content-Disposition: form-data; name=\"chat_id\"\r\n\r\n"
                + String(CHAT_ID) + "\r\n"
                "--" + boundary + "\r\n"
                "Content-Disposition: form-data; name=\"photo\"; filename=\"motion.jpg\"\r\n"
                "Content-Type: image/jpeg\r\n\r\n";
  String tail = "\r\n--" + boundary + "--\r\n";

  uint32_t totalLen = head.length() + fb->len + tail.length();

  // Send HTTP headers
  http_client.println("POST /bot" + String(BOT_TOKEN) + "/sendPhoto HTTP/1.1");
  http_client.println("Host: api.telegram.org");
  http_client.println("Content-Type: multipart/form-data; boundary=" + boundary);
  http_client.println("Content-Length: " + String(totalLen));
  http_client.println("Connection: close");
  http_client.println();

  // Send body
  http_client.print(head);

  // Send image data in chunks
  uint8_t* buf = fb->buf;
  size_t   len = fb->len;
  size_t   chunk = 1024;
  while (len > 0) {
    size_t toWrite = (len < chunk) ? len : chunk;
    http_client.write(buf, toWrite);
    buf += toWrite;
    len -= toWrite;
  }

  http_client.print(tail);

  // Read response
  String response = "";
  long   timeout  = millis() + 5000;
  while (http_client.connected() && millis() < timeout) {
    if (http_client.available()) {
      response += (char)http_client.read();
    }
  }

  if (response.indexOf("\"ok\":true") >= 0) {
    Serial.println("[Telegram] Photo sent successfully.");
  } else {
    Serial.println("[Telegram] Send failed. Response:");
    Serial.println(response.substring(0, 200));
  }

  http_client.stop();
  esp_camera_fb_return(fb);
}

// ─────────────────────────────────────────────────────
// Trigger alarm (buzzer + LED)
// ─────────────────────────────────────────────────────
void triggerAlarm() {
  digitalWrite(LED_PIN,    HIGH);
  digitalWrite(BUZZER_PIN, HIGH);
  delay(ALARM_DURATION);
  digitalWrite(LED_PIN,    LOW);
  digitalWrite(BUZZER_PIN, LOW);
}

// ─────────────────────────────────────────────────────
// Check for Telegram commands from user
// ─────────────────────────────────────────────────────
void checkTelegramCommands() {
  int msgCount = bot.getUpdates(bot.last_message_received + 1);
  while (msgCount) {
    for (int i = 0; i < msgCount; i++) {
      String text     = bot.messages[i].text;
      String chat_id  = bot.messages[i].chat_id;

      Serial.print("Received command: "); Serial.println(text);

      if (text == "/photo") {
        bot.sendMessage(chat_id, "Taking photo on demand...", "");
        captureAndSend();

      } else if (text == "/status") {
        String status = "System status:\n";
        status += "PIR: " + String(digitalRead(PIR_PIN) ? "Motion!" : "Clear") + "\n";
        status += "WiFi: " + WiFi.localIP().toString() + "\n";
        status += "Uptime: " + String(millis() / 1000) + "s";
        bot.sendMessage(chat_id, status, "");

      } else if (text == "/start" || text == "/help") {
        String help = "ESP32-CAM Security System\n\n";
        help += "/photo  — Take a photo now\n";
        help += "/status — System status\n";
        help += "/help   — Show this menu";
        bot.sendMessage(chat_id, help, "");
      }
    }
    msgCount = bot.getUpdates(bot.last_message_received + 1);
  }
}

// ─────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  Serial.println("\n--- ESP32-CAM Security System ---");

  pinMode(PIR_PIN,    INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN,    OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(LED_PIN,    LOW);

  // Connect WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500); Serial.print(".");
  }
  Serial.println("\nWiFi connected: " + WiFi.localIP().toString());

  // SSL for Telegram
  secured_client.setInsecure();

  // Init camera
  if (!initCamera()) {
    Serial.println("Camera failed. Halting.");
    while (true);
  }

  // Warm up PIR (needs ~30 sec to stabilise)
  Serial.println("Warming up PIR sensor (10s)...");
  delay(10000);

  bot.sendMessage(CHAT_ID,
    "Security system online! Send /help for commands.", "");
  Serial.println("System ready. Watching for motion...");
}

// ─────────────────────────────────────────────────────
void loop() {
  unsigned long now = millis();

  // ── Motion detected ───────────────────────────────
  if (digitalRead(PIR_PIN) == HIGH) {
    if (now - lastAlert > COOLDOWN_PERIOD) {
      lastAlert = now;
      Serial.println("MOTION DETECTED!");

      triggerAlarm();       // local buzzer + LED
      captureAndSend();     // photo to Telegram
    } else {
      Serial.println("Motion detected (cooldown active, skipping alert)");
    }
  }

  // ── Check Telegram for commands every 2 sec ───────
  static unsigned long lastCheck = 0;
  if (now - lastCheck > 2000) {
    lastCheck = now;
    checkTelegramCommands();
  }
}