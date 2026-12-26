#include "sound.h"
#include "config.h"
#include "synth.h"
#include <Arduino.h>
#include <ESP_I2S.h>

struct Order { int8_t sound; uint8_t volume; bool repeat; };   // sound -1 = stop
static QueueHandle_t orders;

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
      HWCDCSerial.println("[sound] the audio output did not start");
      continue;
    }
    synth.start(o.sound, o.volume, o.repeat);
    int tail = 12;                                             // a little silence, so the end isn't cut off
    while (synth.active() || tail-- > 0) {
      if (xQueueReceive(orders, &o, 0) == pdTRUE) {
        if (o.sound < 0) synth.stop();
        else { synth.start(o.sound, o.volume, o.repeat); tail = 12; }
      }
      synth.render(mono, 256);
      for (int i = 0; i < 256; i++) stereo[i * 2] = stereo[i * 2 + 1] = mono[i];
      i2s.write((const uint8_t *)stereo, sizeof(stereo));      // waits until there is room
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
