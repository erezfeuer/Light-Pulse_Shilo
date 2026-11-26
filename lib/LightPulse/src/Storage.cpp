#include "Storage.h"
#include <string.h>

namespace lightpulse {
namespace {
constexpr uint8_t kCommit = 0xA5;
uint16_t crc16(const uint8_t* data, uint8_t count) {
    uint16_t crc = 0xFFFF;
    while (count--) {
        crc ^= uint16_t(*data++) << 8;
        for (uint8_t i = 0; i < 8; ++i)
            crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
    }
    return crc;
}
void put16(uint8_t*& out, uint16_t value) {
    *out++ = value & 0xFF;
    *out++ = value >> 8;
}
void put32(uint8_t*& out, uint32_t value) {
    put16(out, value & 0xFFFF);
    put16(out, value >> 16);
}
uint16_t get16(const uint8_t*& in) {
    uint16_t value = *in++;
    value |= uint16_t(*in++) << 8;
    return value;
}
uint32_t get32(const uint8_t*& in) {
    uint32_t value = get16(in);
    value |= uint32_t(get16(in)) << 16;
    return value;
}
bool newer(uint32_t a, uint32_t b) { return int32_t(a - b) > 0; }
uint16_t address(uint8_t slot, uint8_t bank) {
    return (uint16_t(slot) * 2 + bank) * ProgramStore::kRecordSize;
}
}

bool ProgramStore::readRecord(uint8_t slot, uint8_t bank, Program& p, uint32_t& generation) const {
    uint8_t data[kRecordSize];
    const uint16_t base = address(slot, bank);
    for (uint8_t i = 0; i < kRecordSize; ++i) data[i] = bytes_.read(base + i);
    if (data[62] != kCommit || data[0] != 'L' || data[1] != 'P' || data[2] != 1 || data[3] != 52)
        return false;
    if (crc16(data, 60) != (uint16_t(data[60]) | uint16_t(data[61]) << 8)) return false;
    const uint8_t* in = data + 4;
    generation = get32(in);
    p.background.red = *in++;
    p.background.white = *in++;
    p.blockCount = *in++;
    if (*in > 1) return false;
    p.endBackground = *in++ != 0;
    for (uint8_t i = 0; i < kMaxBlocks; ++i) {
        Block& b = p.blocks[i];
        b.pulse.red = *in++;
        b.pulse.white = *in++;
        b.onMs = get32(in);
        b.gapMs = get32(in);
        b.cycles = get16(in);
    }
    return validProgram(p);
}

bool ProgramStore::load(uint8_t slot, Program& program) const {
    if (slot >= kSlots) return false;
    Program a, b;
    uint32_t ga = 0, gb = 0;
    const bool va = readRecord(slot, 0, a, ga);
    const bool vb = readRecord(slot, 1, b, gb);
    if (!va && !vb) return false;
    program = vb && (!va || newer(gb, ga)) ? b : a;
    return true;
}

bool ProgramStore::save(uint8_t slot, const Program& program) {
    if (slot >= kSlots || !validProgram(program)) return false;
    Program scratch;
    uint32_t ga = 0, gb = 0;
    const bool va = readRecord(slot, 0, scratch, ga);
    const bool vb = readRecord(slot, 1, scratch, gb);
    const bool bNewest = vb && (!va || newer(gb, ga));
    const uint8_t bank = bNewest ? 0 : (va ? 1 : 0);
    const uint32_t generation = (bNewest ? gb : (va ? ga : 0)) + 1;
    uint8_t data[kRecordSize] = {};
    data[0] = 'L'; data[1] = 'P'; data[2] = 1; data[3] = 52;
    uint8_t* out = data + 4;
    put32(out, generation);
    *out++ = program.background.red;
    *out++ = program.background.white;
    *out++ = program.blockCount;
    *out++ = program.endBackground ? 1 : 0;
    for (uint8_t i = 0; i < kMaxBlocks; ++i) {
        const Block& b = program.blocks[i];
        *out++ = b.pulse.red;
        *out++ = b.pulse.white;
        put32(out, b.onMs);
        put32(out, b.gapMs);
        put16(out, b.cycles);
    }
    put16(out, crc16(data, 60));
    const uint16_t base = address(slot, bank);
    // commit last; a reset at any earlier byte leaves the previous bank readable
    bytes_.update(base + 62, 0);
    for (uint8_t i = 0; i < 62; ++i) bytes_.update(base + i, data[i]);
    bytes_.update(base + 62, kCommit);
    uint32_t verified = 0;
    return readRecord(slot, bank, scratch, verified) && verified == generation;
}
}
