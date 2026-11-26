#pragma once
#include "Protocol.h"

namespace lightpulse {
class ByteStore {
public:
    virtual uint8_t read(uint16_t address) const = 0;
    virtual void update(uint16_t address, uint8_t value) = 0;
    virtual ~ByteStore() = default;
};

class ProgramStore {
public:
    explicit ProgramStore(ByteStore& bytes) : bytes_(bytes) {}
    bool load(uint8_t slot, Program& program) const;
    bool save(uint8_t slot, const Program& program);
    static constexpr uint16_t kRecordSize = 64;
    static constexpr uint16_t kBytesUsed = kSlots * 2 * kRecordSize;
private:
    ByteStore& bytes_;
    bool readRecord(uint8_t slot, uint8_t bank, Program& p, uint32_t& generation) const;
};
}
