#include <Arduino.h>
#include "esp_camera.h"
#include "SD_MMC.h"
#include "FS.h"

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
#define FLASH_LED_PIN      4

bool sdReady = false;
bool streamActive = false;
bool flashActive = false;
uint32_t prevFrameSig = 0;
unsigned long lastPresenceAlert = 0;

void setupSD() {
  sdReady = SD_MMC.begin("/sdcard", true);
  if (!sdReady) return;
  if (!SD_MMC.exists("/skills")) SD_MMC.mkdir("/skills");
  if (!SD_MMC.exists("/memory")) SD_MMC.mkdir("/memory");

  if (!SD_MMC.exists("/skills/namaste.emo")) {
    File f = SD_MMC.open("/skills/namaste.emo", FILE_WRITE);
    if (f) { f.println("HAPPY|H:NAMASTE|S:110"); f.close(); }
  }
  if (!SD_MMC.exists("/skills/dance.emo")) {
    File f = SD_MMC.open("/skills/dance.emo", FILE_WRITE);
    if (f) { f.println("HAPPY|H:DANCE|S:90"); f.close(); }
  }
}

void setup() {
  Serial.begin(921600);
  pinMode(FLASH_LED_PIN, OUTPUT);
  analogWrite(FLASH_LED_PIN, 0);

  setupSD();

  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM; config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM; config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM; config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM; config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM; config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM; config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM; config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM; config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_RGB565;
  config.frame_size = FRAMESIZE_QQVGA;
  config.fb_count = 2;
  config.grab_mode = CAMERA_GRAB_LATEST;

  esp_camera_init(&config);
}

void loop() {
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd == "C:STREAM:1") streamActive = true;
    else if (cmd == "C:STREAM:0") {
      streamActive = false;
      analogWrite(FLASH_LED_PIN, 0);
      flashActive = false;
    }
    else if (cmd.startsWith("C:SAVE:")) {
      String data = cmd.substring(7);
      int sep = data.indexOf('|');
      if (sep > 0 && sdReady) {
        String name = data.substring(0, sep);
        name.toLowerCase();
        File f = SD_MMC.open("/skills/" + name + ".emo", FILE_WRITE);
        if (f) { f.println(data.substring(sep + 1)); f.close(); }
      }
    }
    else if (cmd.startsWith("C:LOAD:")) {
      String name = cmd.substring(7);
      name.toLowerCase();
      if (sdReady && SD_MMC.exists("/skills/" + name + ".emo")) {
        File f = SD_MMC.open("/skills/" + name + ".emo", FILE_READ);
        String skill = f.readStringUntil('\n');
        f.close();
        Serial.println("SKILL:" + skill);
      }
    }
  }

  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) return;

  uint32_t sum = 0;
  uint32_t samples = 0;
  for (size_t i = 0; i < fb->len; i += 64) {
    sum += fb->buf[i];
    samples++;
  }
  int avg = (samples > 0) ? (sum / samples) : 128;

  if (!flashActive && avg < 42) { analogWrite(FLASH_LED_PIN, 60); flashActive = true; }
  else if (flashActive && avg > 140) { analogWrite(FLASH_LED_PIN, 0); flashActive = false; }

  if (streamActive) {
    Serial.write(0xAA);
    Serial.write(0x55);
    Serial.write(fb->buf, fb->len);
  } else {
    if (prevFrameSig > 0 && abs((long)sum - (long)prevFrameSig) > 18000) {
      if (millis() - lastPresenceAlert > 6000) {
        lastPresenceAlert = millis();
        Serial.println("FACE:DETECTED");
      }
    }
    prevFrameSig = sum;
  }

  esp_camera_fb_return(fb);
  delay(40);
}
