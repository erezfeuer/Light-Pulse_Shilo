#pragma once
#include <stdint.h>

namespace lightpulse {
class Encoder {
public:
    void begin(uint8_t state) { previous_ = state & 3; partial_ = 0; }
    int8_t sample(uint8_t state) {
        state &= 3;
        if (state == previous_) return 0;
        if ((state ^ previous_) == 3) partial_ = 0;
        else {
            const bool forward = (previous_ == 0 && state == 1) || (previous_ == 1 && state == 3) ||
                                 (previous_ == 3 && state == 2) || (previous_ == 2 && state == 0);
            partial_ += forward ? 1 : -1;
        }
        previous_ = state;
        if (partial_ >= 4) { partial_ = 0; return 1; }
        if (partial_ <= -4) { partial_ = 0; return -1; }
        return 0;
    }
private:
    uint8_t previous_ = 0;
    int8_t partial_ = 0;
};

class Button {
public:
    void begin(bool pressed, uint32_t nowMs) { raw_ = stable_ = pressed; changedAt_ = nowMs; }
    bool sample(bool pressed, uint32_t nowMs) {
        if (pressed != raw_) { raw_ = pressed; changedAt_ = nowMs; }
        if (raw_ != stable_ && uint32_t(nowMs - changedAt_) >= 20) {
            stable_ = raw_;
            return stable_;
        }
        return false;
    }
private:
    bool raw_ = false;
    bool stable_ = false;
    uint32_t changedAt_ = 0;
};
}
