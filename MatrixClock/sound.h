// Plays the alarm sounds through the MAX98357A, on a task of its own so nothing else can make it stutter.
#pragma once
#include <stdint.h>

void soundBegin();
void soundPlay(int sound, int volume, bool repeat);
void soundStop();
uint32_t soundCheck();   // how the last sound went: the SoundCheck bits of app.h, plus a count so a new result shows
