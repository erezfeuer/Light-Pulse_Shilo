#include "Runner.h"

namespace lightpulse {
bool Runner::start(const Program& program, uint32_t nowUs) {
    if (active() || !validProgram(program)) return false;
    program_ = program;
    block_ = 0;
    pulse_ = 1;
    phaseStart_ = nowUs;
    ++transitions_;
    maxLateness_ = 0;
    phase_ = Phase::Pulse;
    return true;
}

uint32_t Runner::durationUs() const {
    const Block& b = program_.blocks[block_];
    return (phase_ == Phase::Pulse ? b.onMs : b.gapMs) * 1000UL;
}

void Runner::nextPulse() {
    if (pulse_ == program_.blocks[block_].cycles) {
        ++block_;
        pulse_ = 1;
    } else {
        ++pulse_;
    }
    phase_ = Phase::Pulse;
}

void Runner::tick(uint32_t nowUs) {
    if (!active()) return;
    const uint32_t duration = durationUs();
    const uint32_t elapsed = nowUs - phaseStart_;
    if (elapsed < duration) return;
    const uint32_t late = elapsed - duration;
    if (late > maxLateness_) maxLateness_ = late;
    ++transitions_;
    if (late > kMaxLatenessUs) {
        phase_ = Phase::TimingFault;
        return;
    }
    // anchor to scheduled boundaries to avoid accumulating loop latency
    phaseStart_ += duration;
    if (phase_ == Phase::Gap) {
        nextPulse();
    } else if (block_ + 1 == program_.blockCount && pulse_ == program_.blocks[block_].cycles) {
        phase_ = Phase::Finished;
    } else if (program_.blocks[block_].gapMs == 0) {
        nextPulse();
    } else {
        phase_ = Phase::Gap;
    }
}

void Runner::stop() {
    phase_ = Phase::Stopped;
    ++transitions_;
}

Levels Runner::output() const {
    if (phase_ == Phase::Pulse) return program_.blocks[block_].pulse;
    if (phase_ == Phase::Gap || (phase_ == Phase::Finished && program_.endBackground))
        return program_.background;
    return Levels{};
}

uint32_t Runner::remainingMs(uint32_t nowUs) const {
    if (!active()) return 0;
    const uint32_t elapsed = nowUs - phaseStart_;
    const uint32_t duration = durationUs();
    return elapsed >= duration ? 0 : (duration - elapsed + 999UL) / 1000UL;
}
}
