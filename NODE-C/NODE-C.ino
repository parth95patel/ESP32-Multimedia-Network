#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <driver/i2s.h>

#define I2S_BCLK  26
#define I2S_LRC   25
#define I2S_DOUT  22

// --- NEW: LED Setup ---
#define LED_PIN 2 // Built-in LED on most ESP32s, or connect external LED here
volatile unsigned long lastAudioTime = 0;

void setupI2S() {
  const i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = 16000,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = (i2s_comm_format_t)(I2S_COMM_FORMAT_I2S | I2S_COMM_FORMAT_I2S_MSB),
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 8,
    .dma_buf_len = 64,
    .use_apll = false,
    .tx_desc_auto_clear = true,
    .fixed_mclk = 0
  };

  const i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_BCLK,
    .ws_io_num = I2S_LRC,
    .data_out_num = I2S_DOUT,
    .data_in_num = I2S_PIN_NO_CHANGE
  };

  i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_NUM_0, &pin_config);
}

void OnDataRecv(const uint8_t * mac, const uint8_t *data, int len) {
  // Update time and turn LED ON instantly when data hits
  lastAudioTime = millis();
  digitalWrite(LED_PIN, HIGH);

  size_t bytes_written;
  i2s_write(I2S_NUM_0, data, len, &bytes_written, portMAX_DELAY);
}

void setup() {
  Serial.begin(115200);

  // Initialize LED
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW); // Start with LED OFF

  // Force Channel 1
  WiFi.mode(WIFI_STA);
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(false);

  setupI2S();

  if (esp_now_init() == ESP_OK) {
    esp_now_register_recv_cb(OnDataRecv);
    Serial.println("Audio Receiver Ready!");
  }
}

void loop() {
  // Check if it has been more than 100ms since the last audio packet arrived
  if (millis() - lastAudioTime > 100) {
    digitalWrite(LED_PIN, LOW); // Turn LED OFF
  }

  // Small delay to prevent the loop from overwhelming the CPU
  delay(10);
}
