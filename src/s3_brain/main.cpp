#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <DHT.h>
#include <ESP32Servo.h>
#include <FastLED.h>
#include <driver/i2s.h>
#include <math.h>

// ==========================================
// 1. WI-FI & GEMINI API (Datuliya AI)
// ==========================================
const char* WIFI_SSID      = "realme narzo 60 x";
const char* WIFI_PASS      = "987654321";
const char* GEMINI_API_KEY = "AQ.Ab8RN6J-MWtRLUow3R7D467Y4aWDDmHL1QKI5pzGScwSmyf_JQ"; 
const char* GEMINI_MODEL   = "gemini-2.5-flash";

// ==========================================
// 2. FINAL LOCKED PINS (ESP32-S3 N16R8)
// ==========================================
#define TFT_CS    10
#define TFT_DC     9
#define TFT_RST    8
#define TFT_MOSI  11
#define TFT_SCLK  12

#define MIC_PIN    4
#define SPK_BCLK  15
#define SPK_LRC   16
#define SPK_DIN    7

#define AIN1       1
#define AIN2       2
#define BIN1      42
#define BIN2      41

#define NECK_PIN  40

#define US_TRIG   39
#define US_FRONT  38
#define US_EDGE   48

#define I2C_SDA   21
#define I2C_SCL   47
#define DHT_PIN   45

#define CAM_TX    43
#define CAM_RX    44
#define HAND_TX   17
#define HAND_RX   18

// Silver Foil Capacitive Touch Pads
#define TOUCH_HEAD   5
#define TOUCH_LEFT   6
#define TOUCH_RIGHT 13

// 2x WS2812B LED Strips
#define BASE_LED_PIN    14
#define BASE_NUM_LEDS   22
#define MATRIX_LED_PIN  35
#define MATRIX_NUM_LEDS 36

CRGB baseLeds[BASE_NUM_LEDS];
CRGB matrixLeds[MATRIX_NUM_LEDS];

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_MOSI, TFT_SCLK, TFT_RST);
Adafruit_MPU6050 mpu;
DHT dht(DHT_PIN, DHT11);
Servo neckServo;

enum Mood { IDLE, HAPPY, SHOCK, LISTENING, THINKING };
bool mpuOK = false;
bool autoRoam = false;
bool camViewMode = false;
int turnDir = 0; 
int midLedMode = 0; 
uint16_t *camFrameBuf;

uint32_t baseHeadTouch = 0, baseLeftTouch = 0, baseRightTouch = 0;
unsigned long lastBlink = 0, lastLook = 0, headTouchStart = 0;
int eyeX = 0;
uint8_t rainbowHue = 0;

// ==========================================
// 3. 6x6 MATRIX ICONS (36 LEDs)
// ==========================================
const uint8_t ICON_HEART[36] = {
  0,1,0,0,1,0,
  1,1,1,1,1,1,
  1,1,1,1,1,1,
  0,1,1,1,1,0,
  0,0,1,1,0,0,
  0,0,0,0,0,0
};

const uint8_t ICON_DATULIYA[36] = {
  0,1,0,0,1,0,
  0,0,0,0,0,0,
  1,0,0,0,0,1,
  0,1,1,1,1,0,
  0,0,1,1,0,0,
  0,0,0,0,0,0
};

const uint8_t ICON_ALERT[36] = {
  1,0,0,0,0,1,
  0,1,0,0,1,0,
  0,0,1,1,0,0,
  0,0,1,1,0,0,
  0,1,0,0,1,0,
  1,0,0,0,0,1
};

const uint8_t ICON_LEFT[36] = {
  0,0,0,1,0,0,
  0,0,1,0,0,0,
  0,1,1,1,1,1,
  0,0,1,0,0,0,
  0,0,0,1,0,0,
  0,0,0,0,0,0
};

const uint8_t ICON_RIGHT[36] = {
  0,0,1,0,0,0,
  0,0,0,1,0,0,
  1,1,1,1,1,0,
  0,0,0,1,0,0,
  0,0,1,0,0,0,
  0,0,0,0,0,0
};

void showMatrixIcon(const uint8_t icon[36], CRGB color) {
  for (int i = 0; i < 36; i++) {
    matrixLeds[i] = icon[i] ? color : CRGB::Black;
  }
}

// ==========================================
// 4. 22-LED BASE STRIP CONTROLLER
// ==========================================
void updateBaseLeds(bool sensorAlert, int micAmplitude) {
  bool policeFlash = (millis() / 150) % 2 == 0;
  bool indicatorBlink = (millis() / 250) % 2 == 0;

  if (sensorAlert) {
    baseLeds[0] = policeFlash ? CRGB::Red : CRGB::Blue;
    baseLeds[1] = policeFlash ? CRGB::Red : CRGB::Blue;
    baseLeds[2] = policeFlash ? CRGB::Blue : CRGB::Red;
    baseLeds[3] = policeFlash ? CRGB::Blue : CRGB::Red;

    baseLeds[18] = policeFlash ? CRGB::Blue : CRGB::Red;
    baseLeds[19] = policeFlash ? CRGB::Blue : CRGB::Red;
    baseLeds[20] = policeFlash ? CRGB::Red : CRGB::Blue;
    baseLeds[21] = policeFlash ? CRGB::Red : CRGB::Blue;
  } else {
    for (int i = 0; i <= 3; i++) baseLeds[i] = CRGB::White;
    for (int i = 18; i <= 21; i++) baseLeds[i] = CRGB::White;
  }

  for (int i = 8; i <= 10; i++) {
    if (turnDir == -1 && indicatorBlink) baseLeds[i] = CRGB::OrangeRed;
    else baseLeds[i] = CRGB(40, 0, 0);
  }
  for (int i = 11; i <= 13; i++) {
    if (turnDir == 1 && indicatorBlink) baseLeds[i] = CRGB::OrangeRed;
    else baseLeds[i] = CRGB(40, 0, 0);
  }

  if (midLedMode == 0) {
    int bars = map(constrain(micAmplitude, 0, 1200), 0, 1200, 0, 4);
    for (int b = 0; b < 4; b++) {
      CRGB barCol = (b < bars) ? CHSV(rainbowHue + (b * 40), 255, 255) : CRGB::Black;
      baseLeds[4 + b] = barCol;
      baseLeds[17 - b] = barCol;
    }
  } else {
    for (int b = 0; b < 4; b++) {
      CRGB col = CHSV(rainbowHue + (b * 25), 255, 255);
      baseLeds[4 + b] = col;
      baseLeds[17 - b] = col;
    }
  }
  rainbowHue += 3;
  FastLED.show();
}

// ==========================================
// 5. SPEAKER & DATULIYA FACE + SPLASH SCREEN
// ==========================================
void playChirp(float f1, float f2, int ms) {
  int16_t buf[256];
  size_t written;
  int total = (16000 * ms) / 1000;
  int pos = 0;
  while (pos < total) {
    int chunk = min(256, total - pos);
    for (int i = 0; i < chunk; i++) {
      float f = f1 + (f2 - f1) * ((float)(pos + i) / total);
      buf[i] = (int16_t)(sin(2.0 * PI * f * (pos + i) / 16000.0) * 6500);
    }
    i2s_write(I2S_NUM_1, buf, chunk * 2, &written, portMAX_DELAY);
    pos += chunk;
  }
}

void setupAudio() {
  i2s_config_t cfg = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = 16000,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 4, .dma_buf_len = 256
  };
  i2s_pin_config_t pins = {
    .bck_io_num = SPK_BCLK, .ws_io_num = SPK_LRC,
    .data_out_num = SPK_DIN, .data_in_num = I2S_PIN_NO_CHANGE
  };
  i2s_driver_install(I2S_NUM_1, &cfg, 0, NULL);
  i2s_set_pin(I2S_NUM_1, &pins);
}

void showBootBanner() {
  tft.fillScreen(ST77XX_BLACK);
  tft.drawRoundRect(4, 4, 152, 120, 10, ST77XX_CYAN);
  tft.drawRoundRect(6, 6, 148, 116, 8, ST77XX_BLUE);

  tft.setTextSize(2);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(32, 28);
  tft.println("DATULIYA");

  tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(56, 54);
  tft.println("BABY");

  tft.drawFastHLine(62, 84, 36, ST77XX_WHITE);
  tft.fillRoundRect(71, 85, 6, 9, 2, ST77XX_WHITE);
  tft.fillRoundRect(82, 85, 6, 9, 2, ST77XX_WHITE);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(44, 105);
  tft.println("AI ROBOT OS");
}

void drawDatuliyaFace(Mood m, int offsetX, bool blink) {
  if (camViewMode) return;
  tft.fillScreen(ST77XX_BLACK);
  uint16_t col = ST77XX_CYAN;
  if (m == HAPPY) col = ST77XX_GREEN;
  else if (m == SHOCK) col = ST77XX_RED;

  int lx = 32 + offsetX, rx = 96 + offsetX, y = 30;
  if (blink) {
    tft.fillRoundRect(lx, y + 20, 34, 6, 3, col);
    tft.fillRoundRect(rx, y + 20, 34, 6, 3, col);
    return;
  }

  if (m == HAPPY) {
    tft.fillRoundRect(lx, y + 5, 34, 30, 12, col);
    tft.fillRoundRect(rx, y + 5, 34, 30, 12, col);
    tft.fillCircle(lx + 17, y + 32, 18, ST77XX_BLACK);
    tft.fillCircle(rx + 17, y + 32, 18, ST77XX_BLACK);

    tft.drawFastHLine(60 + offsetX, 82, 40, ST77XX_WHITE);
    tft.drawFastHLine(62 + offsetX, 83, 36, ST77XX_WHITE);
    tft.fillRoundRect(71 + offsetX, 84, 7, 10, 2, ST77XX_WHITE);
    tft.fillRoundRect(82 + offsetX, 84, 7, 10, 2, ST77XX_WHITE);
  } 
  else if (m == SHOCK) {
    tft.fillCircle(lx + 17, y + 22, 20, col);
    tft.fillCircle(rx + 17, y + 22, 20, col);
    tft.fillCircle(lx + 17, y + 22, 7, ST77XX_BLACK);
    tft.fillCircle(rx + 17, y + 22, 7, ST77XX_BLACK);
    tft.drawCircle(80 + offsetX, 92, 10, ST77XX_RED);
  } 
  else {
    tft.fillRoundRect(lx, y, 34, 40, 10, col);
    tft.fillRoundRect(rx, y, 34, 40, 10, col);
    tft.fillCircle(lx + 10, y + 10, 4, ST77XX_WHITE);
    tft.fillCircle(rx + 10, y + 10, 4, ST77XX_WHITE);

    tft.drawFastHLine(66 + offsetX, 86, 28, col);
    tft.fillRect(73 + offsetX, 87, 5, 6, ST77XX_WHITE);
    tft.fillRect(82 + offsetX, 87, 5, 6, ST77XX_WHITE);
  }
}

long readUltrasonic(int echoPin) {
  digitalWrite(US_TRIG, LOW); delayMicroseconds(2);
  digitalWrite(US_TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(US_TRIG, LOW);
  long dur = pulseIn(echoPin, HIGH, 20000);
  return (dur == 0) ? 999 : (dur * 0.034 / 2);
}

void setWheels(int l, int r) {
  digitalWrite(AIN1, l == 1 ? HIGH : LOW);
  digitalWrite(AIN2, l == -1 ? HIGH : LOW);
  digitalWrite(BIN1, r == 1 ? HIGH : LOW);
  digitalWrite(BIN2, r == -1 ? HIGH : LOW);
  if (l < r) turnDir = -1;
  else if (l > r) turnDir = 1;
  else turnDir = 0;
}

// ==========================================
// 6. SETUP
// ==========================================
void setup() {
  Serial.begin(115200);
  Serial1.setRxBufferSize(40960);
  Serial1.begin(921600, SERIAL_8N1, CAM_RX, CAM_TX);
  Serial2.begin(115200, SERIAL_8N1, HAND_RX, HAND_TX);

  camFrameBuf = (uint16_t *)ps_malloc(160 * 120 * 2);

  FastLED.addLeds<WS2812B, BASE_LED_PIN, GRB>(baseLeds, BASE_NUM_LEDS);
  FastLED.addLeds<WS2812B, MATRIX_LED_PIN, GRB>(matrixLeds, MATRIX_NUM_LEDS);
  FastLED.setBrightness(85);
  showMatrixIcon(ICON_DATULIYA, CRGB::Cyan);
  FastLED.show();

  delay(200);
  baseHeadTouch  = touchRead(TOUCH_HEAD);
  baseLeftTouch  = touchRead(TOUCH_LEFT);
  baseRightTouch = touchRead(TOUCH_RIGHT);

  pinMode(AIN1, OUTPUT); pinMode(AIN2, OUTPUT);
  pinMode(BIN1, OUTPUT); pinMode(BIN2, OUTPUT);
  setWheels(0, 0);

  pinMode(US_TRIG, OUTPUT);
  pinMode(US_FRONT, INPUT);
  pinMode(US_EDGE, INPUT);

  neckServo.attach(NECK_PIN);
  neckServo.write(90);

  tft.initR(INITR_BLACKTAB);
  tft.setRotation(3);
  showBootBanner();

  setupAudio();
  playChirp(550, 1100, 160);
  playChirp(850, 1450, 160);
  Serial2.println("H:WAVE_R");

  Wire.begin(I2C_SDA, I2C_SCL);
  mpuOK = mpu.begin();
  dht.begin();

  if (String(WIFI_SSID) != "YOUR_WIFI_NAME") {
    WiFi.begin(WIFI_SSID, WIFI_PASS);
  }

  delay(1600);
drawDatuliyaFace(HAPPY, 0, false);
delay(600);
drawDatuliyaFace(IDLE, 0, false);
}
// ==========================================
// 7. MAIN LOOP
// ==========================================
void loop() {
unsigned long now = millis();
int micAmp = abs(analogRead(MIC_PIN) - 1550);
// 1. Live Camera Feed on TFT (When Cam View Mode is ON)
if (camViewMode && Serial1.available() >= 2) {
if (Serial1.read() == 0xAA && Serial1.read() == 0x55) {
if (Serial1.readBytes((uint8_t *)camFrameBuf, 38400) == 38400) {
for (int i = 0; i < 19200; i++) {
camFrameBuf[i] = (camFrameBuf[i] << 8) | (camFrameBuf[i] >> 8);
}
tft.drawRGBBitmap(0, 4, camFrameBuf, 160, 120);
}
}
}
// 2. SILVER FOIL TOUCH SENSORS
bool headTouched  = (touchRead(TOUCH_HEAD)  > baseHeadTouch  + 6000);
bool leftTouched  = (touchRead(TOUCH_LEFT)  > baseLeftTouch  + 6000);
bool rightTouched = (touchRead(TOUCH_RIGHT) > baseRightTouch + 6000);
if (headTouched) {
if (headTouchStart == 0) headTouchStart = now;
if (now - headTouchStart > 1500) {
headTouchStart = 0;
camViewMode = !camViewMode;
Serial1.println(camViewMode ? "C:STREAM:1" : "C:STREAM:0");
playChirp(1000, 1600, 150);
if (!camViewMode) drawDatuliyaFace(IDLE, 0, false);
delay(600);
}
} else {
if (headTouchStart > 0 && (now - headTouchStart < 1500)) {
showMatrixIcon(ICON_HEART, CRGB::DeepPink);
drawDatuliyaFace(HAPPY, 0, false);
playChirp(800, 1500, 150);
Serial2.println("H:BOTH_UP");
midLedMode = !midLedMode;
delay(500);
showMatrixIcon(ICON_DATULIYA, CRGB::Cyan);
drawDatuliyaFace(IDLE, 0, false);
}
headTouchStart = 0;
}
if (leftTouched) {
showMatrixIcon(ICON_LEFT, CRGB::Yellow);
neckServo.write(125);
setWheels(-1, 1);
updateBaseLeds(false, micAmp);
delay(350);
setWheels(0, 0);
neckServo.write(90);
showMatrixIcon(ICON_DATULIYA, CRGB::Cyan);
}
else if (rightTouched) {
showMatrixIcon(ICON_RIGHT, CRGB::Yellow);
neckServo.write(55);
setWheels(1, -1);
updateBaseLeds(false, micAmp);
delay(350);
setWheels(0, 0);
neckServo.write(90);
showMatrixIcon(ICON_DATULIYA, CRGB::Cyan);
}
// 3. ULTRASONIC SENSE & RED/BLUE HEADLIGHT ALERT
long frontDist = readUltrasonic(US_FRONT);
long edgeDist  = readUltrasonic(US_EDGE);
bool obstacleDetected = (frontDist < 20) || (edgeDist > 12 && edgeDist < 400);
if (obstacleDetected) {
showMatrixIcon(ICON_ALERT, CRGB::Red);
updateBaseLeds(true, micAmp);
if (edgeDist > 12 && edgeDist < 400) {
setWheels(0, 0);
drawDatuliyaFace(SHOCK, 0, false);
playChirp(1200, 400, 180);
setWheels(-1, -1); delay(300);
setWheels(1, -1);  delay(250);
setWheels(0, 0);
drawDatuliyaFace(IDLE, 0, false);
} else if (autoRoam) {
setWheels(1, -1); delay(250);
}
showMatrixIcon(ICON_DATULIYA, CRGB::Cyan);
} else {
updateBaseLeds(false, micAmp);
if (autoRoam) setWheels(1, 1);
}
// 4. GYRO LIFT / TILT REACTION
if (mpuOK) {
sensors_event_t a, g, t;
mpu.getEvent(&a, &g, &t);
if (abs(a.acceleration.x) > 6.5 || abs(a.acceleration.y) > 6.5) {
setWheels(0, 0);
drawDatuliyaFace(SHOCK, 0, false);
playChirp(800, 1600, 120);
Serial2.println("H:BOTH_UP");
delay(700);
drawDatuliyaFace(IDLE, 0, false);
}
}
// 5. FACE DETECTED FROM CAM (ESP-WHO)
if (!camViewMode && Serial1.available()) {
String msg = Serial1.readStringUntil('\n');
msg.trim();
if (msg == "FACE:DETECTED") {
showMatrixIcon(ICON_HEART, CRGB::Green);
drawDatuliyaFace(HAPPY, 0, false);
playChirp(700, 1450, 140);
Serial2.println("H:WAVE_R");
delay(800);
showMatrixIcon(ICON_DATULIYA, CRGB::Cyan);
drawDatuliyaFace(IDLE, 0, false);
}
}
// 6. CLAP REACTION
if (micAmp > 950) {
drawDatuliyaFace(HAPPY, 0, false);
playChirp(700, 1400, 150);
Serial2.println("H:DANCE");
autoRoam = !autoRoam;
if (!autoRoam) setWheels(0, 0);
delay(400);
drawDatuliyaFace(IDLE, 0, false);
}
// 7. IDLE BLINK & GARDAN
if (!camViewMode && now - lastBlink > 3500) {
lastBlink = now;
drawDatuliyaFace(IDLE, eyeX, true); delay(100);
drawDatuliyaFace(IDLE, eyeX, false);
}
if (!camViewMode && now - lastLook > 5000) {
lastLook = now;
int dir = random(-1, 2);
eyeX = dir * 12;
neckServo.write(90 - (dir * 25));
drawDatuliyaFace(IDLE, eyeX, false);
}
}

---

#### **File 5: `.github/workflows/build.yml`** *(सबसे आखिरी में डालें)*

```yaml
name: Build Datuliya AI Firmware

on:
  push:
    branches: [ main ]
  workflow_dispatch:

jobs:
  build_datuliya_os:
    runs-on: ubuntu-latest
    steps:
      - name: Checkout Repo
        uses: actions/checkout@v4

      - name: Setup Python
        uses: actions/setup-python@v5
        with:
          python-version: '3.11'

      - name: Install PlatformIO & Esptool
        run: pip install -U platformio esptool

      - name: Compile All 3 Boards
        run: pio run

      - name: Merge Binaries for 0x0 Mobile Flash
        run: |
          mkdir -p release_zip
          
          esptool.py --chip esp32s3 merge_bin -o release_zip/Datuliya_S3_0x0.bin \
            --flash_mode dio --flash_freq 80m --flash_size 16MB \
            0x0 .pio/build/esp32s3/bootloader.bin \
            0x8000 .pio/build/esp32s3/partitions.bin \
            0x10000 .pio/build/esp32s3/firmware.bin

          esptool.py --chip esp32 merge_bin -o release_zip/Datuliya_CAM_0x0.bin \
            --flash_mode dio --flash_freq 40m --flash_size 4MB \
            0x1000 .pio/build/esp32cam/bootloader.bin \
            0x8000 .pio/build/esp32cam/partitions.bin \
            0x10000 .pio/build/esp32cam/firmware.bin

          cp .pio/build/nodemcu/firmware.bin release_zip/Datuliya_NodeMCU_0x0.bin

      - name: Upload Ready Firmware ZIP
        uses: actions/upload-artifact@v4
        with:
          name: Datuliya_Robot_0x0_Firmware
          path: release_zip/
