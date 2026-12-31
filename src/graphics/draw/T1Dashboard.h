#pragma once
#include <stdint.h>

class OLEDDisplay;
namespace T1Dashboard
{
void draw(OLEDDisplay *display);
bool input(int key);
bool live();
void boot(OLEDDisplay *, const char *);
void endBoot();
void notifyMessage();
void press();
void release();
bool animating();
void transferred(unsigned transferUs);
bool swapped();
uint8_t palette();
} // namespace T1Dashboard
