// Sends a picture to the four MAX7219 chips.
#pragma once
#include "canvas.h"

void matrixBegin();
void matrixShow(const Canvas &c, int brightness, bool upsideDown, bool otherPanel);
