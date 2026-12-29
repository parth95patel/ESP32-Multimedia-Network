#include "LocalConfig.h"
#include "esp_camera.h"
#include <WiFi.h>
#include <ArduinoWebsockets.h>
#include <esp_wifi.h>

// --- Camera Pins (AI Thinker) ---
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

// --- Signal Strength LEDs ---
#define LED_GREEN  14
#define LED_YELLOW 15
#define LED_RED    13

// --- WiFi / Network ---
const char* ssid = PROJECT_SSID;
const char* password = PROJECT_PASSWORD;
const char* websockets_server_host = "192.168.1.1";
const uint16_t websockets_server_port = 8888;

using namespace websockets;
WebsocketsClient client;

unsigned long lastRssiCheck = 0;

void updateSignalLEDs(long rssi) {
  // Turn all off first
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_RED, LOW);

  if (rssi > -60) {
    digitalWrite(LED_GREEN, HIGH);  // Strong
  } else if (rssi <= -60 && rssi > -80) {
    digitalWrite(LED_YELLOW, HIGH); // Medium
  } else {
    digitalWrite(LED_RED, HIGH);    // Weak/Disconnected
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_RED, OUTPUT);

  // --- Camera Configuration ---
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  if(psramFound()){
    config.frame_size = FRAMESIZE_QVGA;
    config.jpeg_quality = 12;
    config.fb_count = 2;
  } else {
    config.frame_size = FRAMESIZE_QVGA;
    config.jpeg_quality = 12;
    config.fb_count = 1;
  }

  esp_camera_init(&config);

  // --- WiFi Setup ---
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  // Blink Red while connecting
  while (WiFi.status() != WL_CONNECTED) {
    digitalWrite(LED_RED, !digitalRead(LED_RED));
    delay(500);
  }

  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(false);

  while(!client.connect(websockets_server_host, websockets_server_port, "/")){
    delay(500);
  }
}

void loop() {
  if (client.available()) {
    camera_fb_t *fb = esp_camera_fb_get();
    if(fb && fb->format == PIXFORMAT_JPEG){
      client.sendBinary((const char*) fb->buf, fb->len);
    }
    if(fb) esp_camera_fb_return(fb);
  } else {
    client.connect(websockets_server_host, websockets_server_port, "/");
  }

  // RSSI Check every 2 seconds
  if (millis() - lastRssiCheck > 2000) {
    updateSignalLEDs(WiFi.RSSI());
    lastRssiCheck = millis();
  }

  delay(10);
}
