#include <Arduino.h>
#include <ESP_I2S.h>
#include <math.h>
#include "audio.h"
#include "config.h"

const char *TUNE_NAME[TUNE_COUNT] = {"Chime", "Westminster", "Ode to Joy", "Arcade", "Beeps"};

// A note: MIDI number (0 = rest, 255 = 2 kHz beep), length in ms, and voice (0 bell, 1 square)
struct Note { uint8_t midi; uint16_t ms; uint8_t voice; };
#define END {0, 0, 9}

static const Note T_CHIME[] = {{84, 220, 0}, {88, 220, 0}, {91, 220, 0}, {96, 700, 0}, END};
// Westminster Quarters (1793, public domain): the first two phrases
static const Note T_WEST[] = {{76, 520, 0}, {72, 520, 0}, {74, 520, 0}, {67, 900, 0},
                              {67, 520, 0}, {74, 520, 0}, {76, 520, 0}, {72, 1100, 0}, END};
// Beethoven, Ode to Joy (public domain)
static const Note T_ODE[] = {{76, 280, 0}, {76, 280, 0}, {77, 280, 0}, {79, 280, 0}, {79, 280, 0}, {77, 280, 0}, {76, 280, 0}, {74, 280, 0},
                             {72, 280, 0}, {72, 280, 0}, {74, 280, 0}, {76, 280, 0}, {76, 420, 0}, {74, 140, 0}, {74, 700, 0}, END};
static const Note T_ARCADE[] = {{72, 70, 1}, {76, 70, 1}, {79, 70, 1}, {84, 70, 1}, {74, 70, 1}, {78, 70, 1}, {81, 70, 1}, {86, 70, 1},
                                {76, 70, 1}, {80, 70, 1}, {83, 70, 1}, {88, 70, 1}, {0, 60, 1}, {96, 420, 1}, END};
static const Note T_BEEPS[] = {{255, 100, 1}, {0, 100, 1}, {255, 100, 1}, {0, 100, 1}, {255, 100, 1}, {0, 100, 1}, {255, 100, 1}, END};
static const Note *TUNES[TUNE_COUNT] = {T_CHIME, T_WEST, T_ODE, T_ARCADE, T_BEEPS};

static const int RATE = 22050;
static I2SClass i2s;
static volatile int reqTune = -1;
static volatile bool reqRepeat = false, stopFlag = false, playing = false;
static volatile uint8_t vol = 70;
static TaskHandle_t task;
static int16_t buf[256 * 2];

void audioVolume(uint8_t pct) { vol = pct > 100 ? 100 : pct; }
bool audioPlaying() { return playing || reqTune >= 0; }
void audioStop() { stopFlag = true; reqTune = -1; }
void audioPlay(int tune, bool repeat) {
  if (tune < 0 || tune >= TUNE_COUNT || vol == 0) return;
  stopFlag = true;  // interrupt anything already playing
  reqRepeat = repeat; reqTune = tune;
  if (task) xTaskNotifyGive(task);
}

static void quietPins() {  // the amp hisses if its inputs float
  for (int p : {I2S_BCLK, I2S_LRCK, I2S_DOUT}) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
}

// writes `ms` of one note (or silence); returns false if asked to stop
static bool renderNote(const Note &n) {
  float f = n.midi == 255 ? 2000.f : (n.midi ? 440.f * powf(2.f, (n.midi - 69) / 12.f) : 0.f);
  long total = (long)n.ms * RATE / 1000;
  float ph = 0, dph = 2.f * (float)M_PI * f / RATE;
  float amp = 9000.f * vol / 100.f;
  float tau = (n.ms / 1000.f) * (n.voice == 0 ? 0.45f : 4.f);
  for (long i = 0; i < total;) {
    if (stopFlag) return false;
    int k = 0;
    for (; k < 256 && i < total; k++, i++) {
      float t = (float)i / RATE, v = 0;
      if (f > 0) {
        float env = expf(-t / tau) * fminf(1.f, t * 200.f);            // 5 ms attack
        float rel = fminf(1.f, (float)(total - i) / (RATE * 0.008f));  // 8 ms release
        if (n.voice == 0) v = sinf(ph) + 0.35f * sinf(2 * ph) + 0.12f * sinf(3 * ph);
        else v = tanhf(3.f * sinf(ph)) * 0.7f;
        v *= env * rel * amp;
        ph += dph; if (ph > 2 * (float)M_PI) ph -= 2 * (float)M_PI;
      }
      buf[k * 2] = buf[k * 2 + 1] = (int16_t)v;
    }
    i2s.write((uint8_t *)buf, k * 4);
  }
  return true;
}

static void audioTask(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    int tune = reqTune;
    if (tune < 0) continue;
    reqTune = -1; stopFlag = false; playing = true;
    i2s.setPins(I2S_BCLK, I2S_LRCK, I2S_DOUT);
    if (!i2s.begin(I2S_MODE_STD, RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) { Serial.println("[audio] I2S start failed"); playing = false; continue; }
    bool go = true;
    do {
      for (const Note *n = TUNES[tune]; n->voice != 9 && go; n++) go = renderNote(*n);
      if (go && reqRepeat) go = renderNote({0, 1400, 0});  // gap between repeats
    } while (go && reqRepeat && !stopFlag);
    memset(buf, 0, sizeof buf);
    i2s.write((uint8_t *)buf, sizeof buf);
    i2s.end();
    quietPins();
    playing = false;
    if (reqTune >= 0) xTaskNotifyGive(task);  // a new tune was asked for while stopping
  }
}

void audioBegin() {
  quietPins();
  xTaskCreatePinnedToCore(audioTask, "audio", 4096, nullptr, 2, &task, 0);
}
