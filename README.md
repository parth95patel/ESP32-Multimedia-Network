# Four-node ESP32 multimedia network

A live camera feed, push-to-talk audio and keypad messages operate together on four boards. Node B displays the video and sends audio and keypresses to separate receivers. This is a hub-and-spoke design. The firmware does not route packets between peers or provide multi-hop mesh networking.

```mermaid
flowchart TD
    A["A · ESP32-CAM"] -->|"JPEG over WebSocket"| B["B · ESP32 hub and TFT"]
    M["I2S microphone and push button"] --> B
    K["4 × 4 keypad"] --> B
    B -->|"ESP-NOW audio"| C["C · I2S audio output"]
    B -->|"ESP-NOW keypresses"| D["D · SSD1306 OLED"]
```

## Firmware and hardware

| Sketch | Board target used for compilation | Connections |
|---|---|---|
| [A](NODE-A/NODE-A.ino) | AI Thinker ESP32-CAM | Onboard camera, optional green/yellow/red indicators on GPIO 14/15/13 |
| [B](NODE-B/NODE-B.ino) | ESP32 Dev Module | ILI9341, I2S microphone, push button and matrix keypad |
| [C](NODE-C/NODE-C.ino) | ESP32 Dev Module | I2S DAC or amplifier, speaker on amplifier output, activity LED on GPIO 2 |
| [D](NODE-D/NODE-D.ino) | AI Thinker ESP32-CAM | 128 × 64 SSD1306 at 0x3C, SDA 14 and SCL 15 |

### Hub and audio wiring

| Signal | GPIO |
|---|---|
| B display SCK / MOSI / MISO | 18 / 23 / 19 |
| B display CS / DC / reset | 15 / 2 / 4 |
| B microphone WS / BCLK / data in | 25 / 26 / 22 |
| B push-to-talk | 32 to ground, internal pull-up |
| B keypad rows in order | 33 / 27 / 14 / 12 |
| B keypad columns in order | 21 / 16 / 17 / 5 |
| C amplifier LRCLK / BCLK / data out from ESP32 | 25 / 26 / 22 |

Use a common ground for each board and its peripherals. Check each module's supply requirements. Use a hub with GPIO 16 and 17 available. Leave the touch controller disconnected and disable TOUCH_CS in the TFT setup for B because GPIO 5 is a keypad column. The active display CS is GPIO 15.

## Reproduce the demo

1. Use Espressif Arduino ESP32 **2.0.14**. The sketches use the 2.x ESP-NOW callback signatures. Install ArduinoWebsockets 0.5.4, TFT_eSPI 2.5.43, TJpg_Decoder 1.1.0, Keypad 3.1.1, Adafruit GFX 1.12.6 and Adafruit SSD1306 2.5.16 with their dependencies. Start with TFT_eSPI Setup42_ILI9341_ESP32 and apply the touch change above.
2. Flash C and D first. Read D's station MAC from the 115200 baud serial monitor. For C, temporarily add `Serial.println(WiFi.macAddress());` just after `WiFi.mode(WIFI_STA);` and read its station MAC at 115200 baud.
3. In A and B copy Config.example.h to LocalConfig.h. Set matching Wi-Fi names and a new private password. In B replace NODE_C_MAC and NODE_D_MAC with the respective six hexadecimal bytes. Keep these ignored files local.
4. Start B before A. B hosts the access point and listens on 192.168.1.1 port 8888. A sends 320 × 240 JPEG frames using a 20 MHz camera clock. ESP-NOW peers use channel 1.
5. Watch the TFT while holding the button and speaking. C should play the audio. Press keypad keys and confirm they appear on D. The star key clears the display. After ten characters the next key starts a new string.

The audio task reads 16 kHz mono, 16-bit samples in blocks of up to 120 samples (240 bytes). If video works but audio or text fails, verify the corresponding station MAC and channel. For silent audio also check the left-channel selection and button wiring.

## Verification and limits

The builder confirmed simultaneous video, audio and keypad operation on the original hardware. A separate compile check passed for all four sketches using example settings and the installed Setup42 profile. The touch configuration change above is a wiring precaution and has not been tested on hardware here. No throughput or range benchmarks were recorded. ESP-NOW peer encryption is disabled and the WebSocket stream uses no TLS. Use only for controlled demos without sensitive content.
