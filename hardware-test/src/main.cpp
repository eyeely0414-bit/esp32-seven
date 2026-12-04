#include <Arduino.h>
#include <ESP_I2S.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>

// Stand-alone ESP32-S3 counter test: KY-024 Hall module + MAX98357A + ST7789.
namespace {
// Hall module: VCC -> 3V3, GND -> GND, DO -> GPIO18. AO is unused.
constexpr int kHallPin = 18;

// MAX98357A: BCLK -> GPIO15, LRC -> GPIO16, DIN -> GPIO7.
// Keep amplifier VIN at 5V and SD connected to 3V3 to enable the amplifier.
constexpr int kAmpBclk = 15;
constexpr int kAmpLrc = 16;
constexpr int kAmpData = 7;
constexpr uint32_t kSampleRate = 16000;

// ST7789 1.54-inch, 240x240 display. These pins were used in the screen test.
constexpr int kTftSck = 21;
constexpr int kTftMosi = 47;
constexpr int kTftDc = 40;
constexpr int kTftRst = 45;
constexpr int kTftCs = 41;
constexpr int kTftBl = 42;
constexpr int kTftWidth = 240;
constexpr int kTftHeight = 240;

I2SClass i2s;
Adafruit_ST7789 tft(kTftCs, kTftDc, kTftRst);
volatile uint32_t hallCount = 0;
volatile uint32_t lastHallUs = 0;
bool audioReady = false;
bool screenReady = false;
uint32_t lastDisplayedCount = UINT32_MAX;

void IRAM_ATTR onHallFallingEdge() {
  const uint32_t now = micros();
  // KY-024 comparator output is normally active-low. Count once per pulse.
  if (now - lastHallUs >= 50000) {
    ++hallCount;
    lastHallUs = now;
  }
}

bool startAudio() {
  i2s.setPins(kAmpBclk, kAmpLrc, kAmpData, -1);
  return i2s.begin(I2S_MODE_STD, kSampleRate, I2S_DATA_BIT_WIDTH_32BIT,
                   I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH);
}

void playTone(uint16_t frequencyHz, uint16_t durationMs) {
  if (!audioReady || frequencyHz == 0) return;

  const uint32_t frameCount = kSampleRate * durationMs / 1000;
  const uint32_t period = max<uint32_t>(2, kSampleRate / frequencyHz);
  constexpr int32_t amplitude = 8000000;
  for (uint32_t frame = 0; frame < frameCount; ++frame) {
    const int32_t sample = ((frame % period) < (period / 2))
                               ? amplitude
                               : -amplitude;
    i2s.write(&sample, sizeof(sample));  // Left sample
    i2s.write(&sample, sizeof(sample));  // Right sample
  }
}

void drawCount(uint32_t count) {
  if (!screenReady) return;

  tft.fillScreen(ST77XX_BLACK);
  tft.fillRect(0, 0, kTftWidth, 48, ST77XX_BLUE);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(44, 15);
  tft.print("HALL COUNTER");

  tft.setTextColor(ST77XX_CYAN);
  tft.setTextSize(2);
  tft.setCursor(78, 76);
  tft.print("COUNT");

  const String value(count);
  tft.setTextColor(ST77XX_YELLOW);
  tft.setTextSize(4);
  int16_t x1 = 0, y1 = 0;
  uint16_t textWidth = 0, textHeight = 0;
  tft.getTextBounds(value, 0, 0, &x1, &y1, &textWidth, &textHeight);
  const int16_t x = max<int16_t>(4, (kTftWidth - textWidth) / 2);
  tft.setCursor(x, 112);
  tft.print(value);

  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(1);
  tft.setCursor(25, 205);
  tft.print("Move magnet past sensor");
  lastDisplayedCount = count;
}

void printHelp() {
  Serial.println("Commands: t=test beep, c=show count, r=reset count");
  Serial.println("Count is triggered by a falling edge on Hall DO/GPIO18.");
}
}  // namespace

void setup() {
  Serial.begin(115200);
  delay(700);
  Serial.println("\n=== ESP32-S3 Hall counter ===");

  pinMode(kHallPin, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(kHallPin), onHallFallingEdge,
                  FALLING);

  pinMode(kTftBl, OUTPUT);
  digitalWrite(kTftBl, HIGH);
  SPI.begin(kTftSck, -1, kTftMosi, kTftCs);
  tft.init(kTftWidth, kTftHeight);
  tft.setRotation(0);
  screenReady = true;
  drawCount(0);
  Serial.println("SCREEN: ready");

  audioReady = startAudio();
  Serial.printf("AMP: I2S %s (BCLK=%d LRC=%d DIN=%d)\n",
                audioReady ? "ready" : "init failed", kAmpBclk, kAmpLrc,
                kAmpData);
  Serial.println("AMP: VIN=5V; SD must be tied to 3V3");
  printHelp();
}

void loop() {
  if (Serial.available()) {
    const char command = static_cast<char>(Serial.read());
    if (command == 't') {
      Serial.println("AMP: test beep");
      playTone(880, 140);
    } else if (command == 'c') {
      noInterrupts();
      const uint32_t count = hallCount;
      interrupts();
      Serial.printf("HALL: count=%lu DO=%d\n",
                    static_cast<unsigned long>(count), digitalRead(kHallPin));
    } else if (command == 'r') {
      noInterrupts();
      hallCount = 0;
      interrupts();
      drawCount(0);
      Serial.println("HALL: count reset");
    }
  }

  noInterrupts();
  const uint32_t count = hallCount;
  interrupts();

  if (count != lastDisplayedCount) {
    const bool countIncreased = count > lastDisplayedCount;
    drawCount(count);
    if (countIncreased) {
      Serial.printf("HALL: count=%lu -> beep\n",
                    static_cast<unsigned long>(count));
      playTone(880, 140);
    }
  }

  static uint32_t lastReportMs = 0;
  if (millis() - lastReportMs >= 1000) {
    lastReportMs = millis();
    Serial.printf("STATUS: hall_count=%lu DO=%d\n",
                  static_cast<unsigned long>(count), digitalRead(kHallPin));
  }
}
