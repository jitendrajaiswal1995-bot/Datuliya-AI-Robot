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
#include <ESP_I2S.h>
#include <math.h>

// ==========================================
// 1. WI-FI & GEMINI API (Datuliya AI)
// ==========================================
const char* WIFI_SSID      = "realme narzo 60 x";
const char* WIFI_PASS      = "987654321";
const char* GEMINI_API_KEY = "AQ.Ab8RN6J-MWtRLUow3R7D467Y4aWDDmHL1QKI5pzGScwSmyf_JQ"; // Yahan apni AIzaSy... wali API Key dalein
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
I2SClass i2sSpk;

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
      CRGB barCol = (b < bars) ? CRGB(CHSV(rainbowHue + (b * 40), 255, 255)) : CRGB(CRGB::Black);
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
// 5. SPEAKER (ESP_I2S) & DATULIYA FACE
// ==========================================
void playChirp(float f1, float f2, int ms) {
  int16_t buf[256];
  int total = (16000 * ms) / 1000;
  int pos = 0;
  while (pos < total) {
    int chunk = min(256, total - pos);
    for (int i = 0; i < chunk; i++) {
      float f = f1 + (f2 - f1) * ((float)(pos + i) / total);
      buf[i] = (int16_t)(sin(2.0 * PI * f * (pos + i) / 16000.0) * 6500);
    }
    i2sSpk.write((uint8_t*)buf, chunk * 2);
    pos += chunk;
  }
}

void setupAudio() {
  i2sSpk.setPins(SPK_BCLK, SPK_LRC, SPK_DIN);
  i2sSpk.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO);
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

  // 1. Live Camera Feed on TFT
  if (camViewMode && Serial1.available() >= 2) {
    if (Serial1.read() == 0xAA && Serial1.read() == 0x55) {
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
// === END OF FILE ===
