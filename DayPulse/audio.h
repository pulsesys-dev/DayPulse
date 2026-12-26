// DayPulse - tunes through the Guition's NS4168 I2S amplifier (speaker socket P7, JST 1.25 2-pin).
#pragma once
#include <stdint.h>

enum Tune { TUNE_CHIME, TUNE_WESTMINSTER, TUNE_ODE, TUNE_ARCADE, TUNE_BEEPS, TUNE_COUNT };
extern const char *TUNE_NAME[TUNE_COUNT];

void audioBegin();
void audioPlay(int tune, bool repeat);   // repeat = loop with a short gap until audioStop()
void audioStop();
bool audioPlaying();
void audioVolume(uint8_t pct);           // 0-100
