#include "matrix.h"
#include "config.h"
#include <Arduino.h>
#include <SPI.h>

// MAX7219 registers. Registers 1 to 8 hold the eight rows.
enum { REG_DECODE = 0x09, REG_BRIGHTNESS = 0x0A, REG_SCAN = 0x0B, REG_ON = 0x0C, REG_TEST = 0x0F };
static const int CHIPS = 4;

static void sendRow(uint8_t reg, const uint8_t data[CHIPS]) {   // data[0] is the chip furthest from the DIN end
  SPI.beginTransaction(SPISettings(MATRIX_SPI_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_MATRIX_CS, LOW);
  for (int i = 0; i < CHIPS; i++) { SPI.transfer(reg); SPI.transfer(data[i]); }
  digitalWrite(PIN_MATRIX_CS, HIGH);
  SPI.endTransaction();
}

static void sendAll(uint8_t reg, uint8_t value) {
  uint8_t data[CHIPS];
  for (int i = 0; i < CHIPS; i++) data[i] = value;
  sendRow(reg, data);
}

static void configure(int brightness) {
  sendAll(REG_TEST, 0);
  sendAll(REG_DECODE, 0);
  sendAll(REG_SCAN, 7);
  sendAll(REG_BRIGHTNESS, constrain(brightness, 0, MAX_BRIGHTNESS));
  sendAll(REG_ON, 1);
}

void matrixBegin() {
  pinMode(PIN_MATRIX_CS, OUTPUT);
  digitalWrite(PIN_MATRIX_CS, HIGH);
  SPI.begin(PIN_MATRIX_CLK, -1, PIN_MATRIX_DIN, -1);
  for (int y = 1; y <= 8; y++) sendAll(y, 0);
  configure(0);
}

void matrixShow(const Canvas &c, int brightness, bool upsideDown, bool otherPanel) {
  static int lastBrightness = -1;
  static uint32_t configuredAt = 0;
  // Repeating the set-up every second repairs a chip that was upset by a power dip or noise.
  if (brightness != lastBrightness || millis() - configuredAt > 1000) {
    configure(brightness);
    lastBrightness = brightness;
    configuredAt = millis();
  }
  Canvas p = c;
  if (upsideDown) {
    p.clear();
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (c.get(x, y)) p.set(W - 1 - x, H - 1 - y);
  }
  for (int r = 0; r < 8; r++) {
    uint8_t data[CHIPS];
    for (int chip = 0; chip < CHIPS; chip++) {
      if (!otherPanel) data[chip] = (uint8_t)(p.row[r] >> (24 - chip * 8));   // FC-16: a register is a row, bit 7 on the left
      else {                                                                 // others: a register is a column
        uint8_t bits = 0;
        for (int y = 0; y < 8; y++) if (p.get(chip * 8 + r, y)) bits |= 1 << y;
        data[chip] = bits;
      }
    }
    sendRow(r + 1, data);
  }
}
