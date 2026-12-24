#pragma once

#include <cstdint>

namespace FieldCountdown
{
void start(uint32_t seconds);
void cancel();
uint32_t remainingSeconds();
void notifyApproach();
} // namespace FieldCountdown
