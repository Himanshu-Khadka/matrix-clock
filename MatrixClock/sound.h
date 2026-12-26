// Plays the alarm sounds through the MAX98357A, on a task of its own so nothing else can make it stutter.
#pragma once

void soundBegin();
void soundPlay(int sound, int volume, bool repeat);
void soundStop();
