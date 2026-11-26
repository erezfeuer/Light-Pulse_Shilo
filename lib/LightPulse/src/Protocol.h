#pragma once
#include <stdint.h>

namespace lightpulse {
constexpr uint8_t kMaxBlocks = 4;
constexpr uint8_t kSlots = 4;
constexpr uint32_t kMinPulseMs = 10;
constexpr uint32_t kMaxTimeMs = 3600000UL;
constexpr uint16_t kMaxCycles = 9999;

struct Levels {
    uint8_t red = 0;
    uint8_t white = 0;
    bool operator==(const Levels& other) const {
        return red == other.red && white == other.white;
    }
    bool operator!=(const Levels& other) const { return !(*this == other); }
};

struct Block {
    Levels pulse;
    uint32_t onMs = 100;
    uint32_t gapMs = 2000;
    uint16_t cycles = 10;
};

struct Program {
    Levels background;
    uint8_t blockCount = 1;
    bool endBackground = true;
    Block blocks[kMaxBlocks];
};

inline Program defaultProgram() {
    Program p;
    for (uint8_t i = 0; i < kMaxBlocks; ++i) p.blocks[i].pulse.red = 20;
    return p;
}

inline bool validLevels(Levels l) { return l.red <= 100 && l.white <= 100; }
inline bool validProgram(const Program& p) {
    if (!validLevels(p.background) || p.blockCount < 1 || p.blockCount > kMaxBlocks) return false;
    for (uint8_t i = 0; i < kMaxBlocks; ++i) {
        const Block& b = p.blocks[i];
        if (!validLevels(b.pulse) || b.onMs < kMinPulseMs || b.onMs > kMaxTimeMs ||
            b.gapMs > kMaxTimeMs || (b.gapMs != 0 && b.gapMs < kMinPulseMs) ||
            b.cycles == 0 || b.cycles > kMaxCycles) return false;
    }
    return true;
}

inline uint32_t totalCycles(const Program& p) {
    uint32_t result = 0;
    for (uint8_t i = 0; i < p.blockCount; ++i) result += p.blocks[i].cycles;
    return result;
}

inline uint64_t totalDurationMs(const Program& p) {
    uint64_t result = 0;
    for (uint8_t i = 0; i < p.blockCount; ++i) {
        const Block& b = p.blocks[i];
        // include the outgoing block's gap before the next block, but no final gap
        const uint16_t gaps = b.cycles - (i + 1 == p.blockCount ? 1 : 0);
        result += uint64_t(b.onMs) * b.cycles + uint64_t(b.gapMs) * gaps;
    }
    return result;
}
}
