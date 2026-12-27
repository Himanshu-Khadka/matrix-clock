#include "sound.h"
#include "app.h"
#include "config.h"
#include "synth.h"
#include <Arduino.h>
#include <ESP_I2S.h>
#include <driver/gpio.h>
#include <soc/gpio_reg.h>

struct Order { int8_t sound; uint8_t volume; bool repeat; };   // sound -1 = stop
static QueueHandle_t orders;
static volatile uint32_t lastCheck = 0;

uint32_t soundCheck() { return lastCheck; }

static void report(uint32_t problems) {
  lastCheck = (lastCheck & ~SOUND_BITS) + SOUND_BITS + 1 + problems;
  HWCDCSerial.printf("[sound] check: %s, code %u\n", problems ? "problem" : "all three signals leave the board", (unsigned)problems);
}

// Listens to the three amplifier pins while a sound plays. Each one has to be seen high and low. A pin that never
// moves is shorted, or the audio output isn't running. A broken wire can't be seen from here.
struct PinWatch {
  uint32_t high = 0, low = 0;
  void begin() {
    high = low = 0;
    for (int pin : {PIN_AMP_BCLK, PIN_AMP_LRC, PIN_AMP_DIN}) gpio_input_enable((gpio_num_t)pin);   // they stay outputs
  }
  void look() { for (int i = 0; i < 400; i++) { const uint32_t now = REG_READ(GPIO_IN_REG); high |= now; low |= ~now; } }
  uint32_t problems() const {
    const uint32_t moved = high & low;
    return (moved >> PIN_AMP_BCLK & 1 ? 0 : SOUND_BCLK_STUCK) | (moved >> PIN_AMP_LRC & 1 ? 0 : SOUND_LRC_STUCK) |
           (moved >> PIN_AMP_DIN & 1 ? 0 : SOUND_DIN_STUCK);
  }
};

static void soundTask(void *) {
  static I2SClass i2s;
  static Synth synth;
  static int16_t mono[256], stereo[512];
  Order o;
  for (;;) {
    // Waits here while silent. The data clock is off then, which puts the amplifier to sleep.
    if (xQueueReceive(orders, &o, portMAX_DELAY) != pdTRUE || o.sound < 0) continue;
    i2s.setPins(PIN_AMP_BCLK, PIN_AMP_LRC, PIN_AMP_DIN);
    if (!i2s.begin(I2S_MODE_STD, SOUND_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
      report(SOUND_NO_START);
      continue;
    }
    synth.start(o.sound, o.volume, o.repeat);
    PinWatch pins;
    pins.begin();
    int blocks = 0;
    bool quiet = !o.volume;                                    // at volume 0 the data pin has nothing to say
    int tail = 12;                                             // a little silence, so the end isn't cut off
    while (synth.active() || tail-- > 0) {
      if (xQueueReceive(orders, &o, 0) == pdTRUE) {
        if (o.sound < 0) synth.stop();
        else { synth.start(o.sound, o.volume, o.repeat); tail = 12; }
      }
      synth.render(mono, 256);
      for (int i = 0; i < 256; i++) stereo[i * 2] = stereo[i * 2 + 1] = mono[i];
      if (i2s.write((const uint8_t *)stereo, sizeof(stereo)) < sizeof(stereo)) {   // waits until there is room
        report(SOUND_NO_FLOW);
        break;
      }
      if (blocks < 30) pins.look();                            // half a second, so a pause between two notes doesn't matter
      if (++blocks == 30 && !quiet) report(pins.problems());
    }
    i2s.end();
  }
}

void soundBegin() {
  orders = xQueueCreate(4, sizeof(Order));
  xTaskCreate(soundTask, "sound", 4096, nullptr, 5, nullptr);
}

void soundPlay(int sound, int volume, bool repeat) {
  Order o = {(int8_t)sound, (uint8_t)volume, repeat};
  xQueueSend(orders, &o, 0);
}

void soundStop() { soundPlay(-1, 0, false); }
