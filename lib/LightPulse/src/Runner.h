#pragma once
#include "Protocol.h"

namespace lightpulse {
enum class Phase : uint8_t { Idle, Pulse, Gap, Finished, Stopped, TimingFault };

class Runner {
public:
    // stop rather than silently compressing phases after a long scheduling stall
    static constexpr uint32_t kMaxLatenessUs = 5000;
    bool start(const Program& program, uint32_t nowUs);
    void tick(uint32_t nowUs);
    void stop();
    bool active() const { return phase_ == Phase::Pulse || phase_ == Phase::Gap; }
    Phase phase() const { return phase_; }
    Levels output() const;
    uint8_t blockIndex() const { return block_; }
    uint16_t pulseIndex() const { return pulse_; }
    const Program& program() const { return program_; }
    uint32_t transitionCount() const { return transitions_; }
    uint32_t maxLatenessUs() const { return maxLateness_; }
    uint32_t phaseStartedUs() const { return phaseStart_; }
    uint32_t remainingMs(uint32_t nowUs) const;
private:
    Program program_;
    Phase phase_ = Phase::Idle;
    uint8_t block_ = 0;
    uint16_t pulse_ = 1;
    uint32_t phaseStart_ = 0;
    uint32_t transitions_ = 0;
    uint32_t maxLateness_ = 0;
    uint32_t durationUs() const;
    void nextPulse();
};
}
