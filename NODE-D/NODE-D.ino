#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

// Custom I2C Pins for ESP32-CAM
#define I2C_SDA 14
#define I2C_SCL 15

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

String inputString = ""; // Stores the typed keys

// Callback function when data is received
void OnDataRecv(const uint8_t * mac, const uint8_t *incomingData, int len) {
  if (len == 1) { // We expect exactly 1 character
    char key = (char)incomingData[0];

    // Logic: Clear screen if '*' is pressed, otherwise add to string
    if (key == '*') {
      inputString = "";
    } else {
      inputString += key;
    }

    // Keep the string from going off-screen (reset after 10 chars)
    if (inputString.length() > 10) {
      inputString = String(key);
    }

    // Update OLED
    display.clearDisplay();
    display.setCursor(0, 20);
    display.print(inputString);
    display.display();
  }
}

void setup() {
  Serial.begin(115200);

  // 1. Initialize Custom I2C for OLED
  Wire.begin(I2C_SDA, I2C_SCL);
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("SSD1306 allocation failed"));
    for(;;);
  }

  display.clearDisplay();
  display.setTextSize(3);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 20);
  display.print("READY");
  display.display();

  // 2. Initialize WiFi and ESP-NOW
  WiFi.mode(WIFI_STA);
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE); // Must be Channel 1!
  esp_wifi_set_promiscuous(false);

  // Print MAC Address so you can add it to Node B!
  Serial.print("NODE D MAC ADDRESS: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() == ESP_OK) {
    esp_now_register_recv_cb(OnDataRecv);
    Serial.println("ESP-NOW Ready.");
  }
}

void loop() {
  // Everything is handled in the OnDataRecv callback
}
