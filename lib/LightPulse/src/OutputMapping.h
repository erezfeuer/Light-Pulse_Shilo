#pragma once
#include <stdint.h>

namespace lightpulse {
// preserve the ranges recovered from the installed controller on 26 november 2026
constexpr uint8_t kRedMaxDuty = 255;
constexpr uint8_t kWhiteMaxDuty = 100;
inline uint8_t pwmCompare(uint8_t level, uint8_t maximum) {
    return uint16_t(level) * maximum / 100;
}
}
