#pragma once
#include <stdint.h>

class OLEDDisplay;
namespace T1Dashboard
{
void draw(OLEDDisplay *display);
bool input(int key);
bool live();
bool swapped();
uint8_t palette();
} // namespace T1Dashboard
