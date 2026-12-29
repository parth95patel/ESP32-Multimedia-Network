#include "LocalConfig.h"
#include <SPI.h>
#include <TFT_eSPI.h>
#include <TJpg_Decoder.h>
#include <ArduinoWebsockets.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <driver/i2s.h>
#include <Keypad.h> // NEW: Keypad Library

// --- Button Setup ---
#define BUTTON_PIN 32

// --- NEW: Keypad Setup ---
const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
byte rowPins[ROWS] = {33, 27, 14, 12};
byte colPins[COLS] = {21, 16, 17, 5};
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// --- WiFi / Network ---
const char* ssid = PROJECT_SSID;
const char* password = PROJECT_PASSWORD;
IPAddress local_ip(192,168,1,1);
IPAddress gateway(192,168,1,1);
IPAddress subnet(255,255,255,0);
using namespace websockets;
WebsocketsServer server;
WebsocketsClient client;

// --- TFT Setup ---
TFT_eSPI tft = TFT_eSPI();
bool tft_output(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t* bitmap) {
  if ( y >= tft.height() ) return 0;
  tft.pushImage(x, y, w, h, bitmap);
  return 1;
}

// --- Audio / I2S Mic Setup ---
#define I2S_WS   25
#define I2S_SCK  26
#define I2S_SD   22
const int GAIN = 20;

// --- ESP-NOW MAC Addresses ---
uint8_t receiverMac[] = NODE_C_MAC;
uint8_t displayMac[] = NODE_D_MAC;

TaskHandle_t AudioTask;

void setupI2SMic() {
  const i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = 16000,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = (i2s_comm_format_t)(I2S_COMM_FORMAT_I2S | I2S_COMM_FORMAT_I2S_MSB),
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 8,
    .dma_buf_len = 64,
    .use_apll = false,
    .tx_desc_auto_clear = false,
    .fixed_mclk = 0
  };
  const i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_SCK,
    .ws_io_num = I2S_WS,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num = I2S_SD
  };
  i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_NUM_0, &pin_config);
}

// ================= AUDIO TASK (RUNS ON CORE 0) =================
void AudioTaskCode(void * parameter) {
  const int samples = 120;
  int16_t audioBuffer[samples];
  size_t bytesRead;

  for(;;) {
    i2s_read(I2S_NUM_0, &audioBuffer, sizeof(audioBuffer), &bytesRead, portMAX_DELAY);

    if (bytesRead > 0 && digitalRead(BUTTON_PIN) == LOW) {
      for (int i = 0; i < samples; i++) {
        int32_t amp = audioBuffer[i] * GAIN;
        audioBuffer[i] = (int16_t)constrain(amp, -32768, 32767);
      }
      // Send ONLY to the Audio Node
      esp_now_send(receiverMac, (uint8_t*)audioBuffer, bytesRead);
    }
    vTaskDelay(2 / portTICK_PERIOD_MS);
  }
}

// ================= SYSTEM SETUP =================
void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  // WiFi & AP Setup
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(ssid, password);
  WiFi.softAPConfig(local_ip, gateway, subnet);

  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(false);

  // Setup ESP-NOW Peers
  if (esp_now_init() == ESP_OK) {
    esp_now_peer_info_t peerAudio = {};
    memcpy(peerAudio.peer_addr, receiverMac, 6);
    peerAudio.channel = 1;
    peerAudio.encrypt = false;
    esp_now_add_peer(&peerAudio);

    // NEW: Register Node D (OLED)
    esp_now_peer_info_t peerDisplay = {};
    memcpy(peerDisplay.peer_addr, displayMac, 6);
    peerDisplay.channel = 1;
    peerDisplay.encrypt = false;
    esp_now_add_peer(&peerDisplay);
  }

  setupI2SMic();

  tft.begin();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setSwapBytes(true);
  TJpgDec.setJpgScale(1);
  TJpgDec.setCallback(tft_output);

  server.listen(8888);

  xTaskCreatePinnedToCore(AudioTaskCode, "AudioTask", 10000, NULL, 1, &AudioTask, 0);
}

// ================= VIDEO & KEYPAD TASK (RUNS ON CORE 1) =================
void loop() {
  // --- 1. Video Processing ---
  if(server.poll()) {
    client = server.accept();
  }

  if(client.available()){
    client.poll();
    WebsocketsMessage msg = client.readBlocking();
    TJpgDec.drawJpg(0, 0, (const uint8_t*)msg.c_str(), msg.length());
  }

  // --- 2. NEW: Keypad Processing ---
  char key = keypad.getKey();
  if (key) {
    // Send the keystroke to Node D
    esp_now_send(displayMac, (uint8_t*)&key, sizeof(key));
    Serial.print("Sent Key: ");
    Serial.println(key);
  }
}
