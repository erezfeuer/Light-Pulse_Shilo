#include "Controller.h"
#include <stdio.h>
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#define LP_PRINT(dst, fmt, ...) snprintf_P(dst, 17, PSTR(fmt), ##__VA_ARGS__)
#else
#define LP_PRINT(dst, fmt, ...) snprintf(dst, 17, fmt, ##__VA_ARGS__)
#endif

namespace lightpulse {
namespace {
uint32_t changed(uint32_t value, int8_t ticks, uint32_t step, uint32_t low, uint32_t high) {
    const int32_t next = int32_t(value) + int32_t(ticks) * int32_t(step);
    if (next < int32_t(low)) return low;
    return next > int32_t(high) ? high : uint32_t(next);
}
uint32_t changedTime(uint32_t value, int8_t ticks, uint32_t step, uint32_t low, uint32_t high) {
    if (!ticks) return value;
    // land on the selected time grid so 2 seconds becomes 1 minute, then 2 minutes
    const uint32_t remainder = value % step;
    if (ticks > 0) value -= remainder;
    else if (remainder) value += step - remainder;
    return changed(value, ticks, step, low, high);
}
uint32_t timeStep(uint8_t index) {
    switch (index) {
        case 0: return 10;
        case 1: return 100;
        case 2: return 1000;
        case 3: return 10000;
        default: return 60000;
    }
}
void formatTime(char (&out)[17], uint32_t ms) {
    if (ms < 1000) LP_PRINT(out, "%lums", static_cast<unsigned long>(ms));
    else if (ms < 60000) LP_PRINT(out, "%lu.%02lus", static_cast<unsigned long>(ms / 1000), static_cast<unsigned long>((ms % 1000) / 10));
    else LP_PRINT(out, "%lum%02lu.%02lus", static_cast<unsigned long>(ms / 60000), static_cast<unsigned long>((ms / 1000) % 60), static_cast<unsigned long>((ms % 1000) / 10));
}
void formatStep(char (&out)[17], uint32_t ms) {
    if (ms < 1000) LP_PRINT(out, "%lums", static_cast<unsigned long>(ms));
    else if (ms < 60000) LP_PRINT(out, "%lus", static_cast<unsigned long>(ms / 1000));
    else LP_PRINT(out, "%lum", static_cast<unsigned long>(ms / 60000));
}
void pad(char (&line)[17]) {
    uint8_t i = strlen(line);
    while (i < 16) line[i++] = ' ';
    line[16] = '\0';
}
}

void Controller::go(Screen screen) {
    screen_ = screen;
    selection_ = 0;
    step_ = 0;
    acceleration_.reset();
}

uint8_t Controller::itemCount() const {
    switch (screen_) {
        case Screen::Home: return 6;
        case Screen::Help: return 6;
        case Screen::Program: return 5 + program_.blockCount;
        case Screen::Block: return 6;
        case Screen::Load:
        case Screen::Save: return kSlots;
        case Screen::Review: return 2;
        default: return 1;
    }
}

void Controller::left(int8_t steps) {
    if (locked()) return;
    if (steps) acceleration_.reset();
    if (screen_ == Screen::Steady) {
        steady_.red = changed(steady_.red, steps, 1, 0, 100);
    } else if (screen_ == Screen::Edit) {
        step_ = changed(step_, steps, 1, 0, stepCount() - 1);
    } else {
        selection_ = changed(selection_, steps, 1, 0, itemCount() - 1);
    }
}

void Controller::right(int8_t steps) {
    acceleration_.reset();
    if (locked()) return;
    if (screen_ == Screen::Steady) steady_.white = changed(steady_.white, steps, 1, 0, 100);
    else if (screen_ == Screen::Edit) editValue(steps);
}

void Controller::rightAt(int8_t steps, uint32_t nowMs) {
    if (screen_ == Screen::Edit && editParent_ == Screen::Block && editSelection_ >= 2) {
        editValue(steps, acceleration_.sample(steps, nowMs));
    } else right(steps);
}

bool Controller::editingLevel() const {
    return (editParent_ == Screen::Program && (editSelection_ == 1 || editSelection_ == 2)) ||
           (editParent_ == Screen::Block && editSelection_ < 2);
}

uint8_t Controller::stepCount() const {
    if (editingLevel()) return 2;
    if (editParent_ == Screen::Block) return editSelection_ == 4 ? 3 : 5;
    return 1;
}

void Controller::beginEdit() {
    editParent_ = screen_;
    editSelection_ = selection_;
    if (screen_ == Screen::Program) {
        switch (selection_) {
            case 1: editValue_ = program_.background.red; break;
            case 2: editValue_ = program_.background.white; break;
            case 3: editValue_ = program_.blockCount; break;
            default: editValue_ = program_.endBackground ? 1 : 0; break;
        }
    } else {
        const Block& b = program_.blocks[block_];
        switch (selection_) {
            case 0: editValue_ = b.pulse.red; break;
            case 1: editValue_ = b.pulse.white; break;
            case 2: editValue_ = b.onMs; break;
            case 3: editValue_ = b.gapMs; break;
            default: editValue_ = b.cycles; break;
        }
    }
    go(Screen::Edit);
    if (editParent_ == Screen::Block && (editSelection_ == 2 || editSelection_ == 3)) {
        if (editValue_ >= 60000) step_ = 4;
        else if (editSelection_ == 3 || editValue_ >= 1000) step_ = 2;
    }
}

void Controller::editValue(int8_t steps, uint8_t multiplier) {
    if (editingLevel()) editValue_ = changed(editValue_, steps, step_ ? 10 : 1, 0, 100);
    else if (editParent_ == Screen::Program) {
        if (editSelection_ == 3) editValue_ = changed(editValue_, steps, 1, 1, kMaxBlocks);
        else editValue_ = changed(editValue_, steps, 1, 0, 1);
    } else if (editSelection_ == 4) {
        const uint32_t step = step_ == 0 ? 1 : (step_ == 1 ? 10 : 100);
        editValue_ = changed(editValue_, steps, step * multiplier, 1, kMaxCycles);
    } else {
        editValue_ = changedTime(editValue_, steps, timeStep(step_) * multiplier, editSelection_ == 2 ? kMinPulseMs : 0, kMaxTimeMs);
        if (editValue_ > 0 && editValue_ < kMinPulseMs) editValue_ = steps < 0 ? 0 : kMinPulseMs;
    }
}

void Controller::finishEdit(bool accept) {
    if (accept) {
        if (editParent_ == Screen::Program) {
            switch (editSelection_) {
                case 1: program_.background.red = editValue_; break;
                case 2: program_.background.white = editValue_; break;
                case 3: program_.blockCount = editValue_; break;
                default: program_.endBackground = editValue_ != 0; break;
            }
        } else {
            Block& b = program_.blocks[block_];
            switch (editSelection_) {
                case 0: b.pulse.red = editValue_; break;
                case 1: b.pulse.white = editValue_; break;
                case 2: b.onMs = editValue_; break;
                case 3: b.gapMs = editValue_; break;
                default: b.cycles = editValue_; break;
            }
        }
        dirty_ = true;
    }
    go(editParent_);
    selection_ = editSelection_;
    if (accept && editParent_ == Screen::Block && editSelection_ == 4) selection_ = 5;
}

void Controller::back() {
    if (locked()) { allOff(); return; }
    if (screen_ == Screen::Edit) { finishEdit(false); return; }
    if (screen_ == Screen::Block) { go(Screen::Program); selection_ = 5 + block_; }
    else if (screen_ == Screen::Review) { go(reviewParent_); selection_ = reviewSelection_; }
    else if (screen_ == Screen::ConfirmLoad) { go(Screen::Load); selection_ = slot_; }
    else if (screen_ == Screen::ConfirmSave) { go(Screen::Save); selection_ = slot_; }
    else {
        const Screen previous = screen_;
        steadyOn_ = false;
        go(Screen::Home);
        if (previous == Screen::Program) selection_ = 1;
        else if (previous == Screen::Load) selection_ = 2;
        else if (previous == Screen::Save) selection_ = 3;
    }
}

void Controller::review() {
    reviewParent_ = screen_;
    reviewSelection_ = selection_;
    go(Screen::Review);
}

void Controller::enter(uint32_t nowUs) {
    if (locked()) { allOff(); return; }
    switch (screen_) {
        case Screen::Home:
            if (selection_ == 0) { steadyOn_ = true; go(Screen::Steady); }
            else if (selection_ == 5) go(Screen::Help);
            else {
                steadyOn_ = false;
                switch (selection_) {
                    case 1: go(Screen::Program); break;
                    case 2: go(Screen::Load); break;
                    case 3: go(Screen::Save); break;
                    default: allOff(); break;
                }
            }
            break;
        case Screen::Steady: go(Screen::Home); break;
        case Screen::Program:
            if (selection_ == 0) review();
            else if (selection_ <= 4) beginEdit();
            else { block_ = selection_ - 5; go(Screen::Block); }
            break;
        case Screen::Block:
            if (selection_ == 5) review(); else beginEdit();
            break;
        case Screen::Edit: finishEdit(true); break;
        case Screen::Review: start(nowUs); break;
        case Screen::Load:
        case Screen::Save:
            slot_ = selection_;
            go(screen_ == Screen::Load ? Screen::ConfirmLoad : Screen::ConfirmSave);
            break;
        case Screen::ConfirmLoad:
            if (!load(slot_)) { message_ = 1; go(Screen::Message); }
            break;
        case Screen::ConfirmSave:
            message_ = save(slot_) ? 2 : 3;
            go(Screen::Message);
            break;
        case Screen::Message: go(Screen::Home); break;
        case Screen::Help: go(Screen::Home); break;
        default: break;
    }
}

void Controller::allOff() {
    runner_.stop();
    steadyOn_ = false;
    go(Screen::Home);
}

bool Controller::start(uint32_t nowUs) {
    if (locked() || !runner_.start(program_, nowUs)) return false;
    steadyOn_ = false;
    go(Screen::Run);
    return true;
}

bool Controller::setProgram(const Program& p) {
    if (locked() || !validProgram(p)) return false;
    program_ = p;
    dirty_ = true;
    go(Screen::Program);
    steadyOn_ = false;
    return true;
}

bool Controller::setSteady(Levels levels) {
    if (locked() || !validLevels(levels)) return false;
    steady_ = levels;
    steadyOn_ = true;
    go(Screen::Steady);
    return true;
}

bool Controller::save(uint8_t slot) {
    if (locked()) return false;
    steadyOn_ = false;
    const bool ok = store_.save(slot, program_);
    if (ok) dirty_ = false;
    return ok;
}

bool Controller::load(uint8_t slot) {
    if (locked()) return false;
    Program loaded;
    if (!store_.load(slot, loaded)) return false;
    program_ = loaded;
    dirty_ = false;
    steadyOn_ = false;
    go(Screen::Program);
    return true;
}

Levels Controller::output() const {
    if (screen_ == Screen::Run) return runner_.output();
    if (screen_ == Screen::Edit && editingLevel()) {
        Levels preview = editParent_ == Screen::Program ? program_.background : program_.blocks[block_].pulse;
        const bool red = editParent_ == Screen::Program ? editSelection_ == 1 : editSelection_ == 0;
        if (red) preview.red = editValue_; else preview.white = editValue_;
        return preview;
    }
    if (steadyOn_) return steady_;
    return Levels{};
}

void Controller::render(char (&a)[17], char (&b)[17], uint32_t nowUs) const {
    a[0] = b[0] = '\0';
    switch (screen_) {
        case Screen::Home:
            if (steadyOn_ && (steady_.red || steady_.white)) LP_PRINT(a, "ON   Light Pulse");
            else LP_PRINT(a, "OFF  Light Pulse");
            switch (selection_) {
                case 0: LP_PRINT(b, ">Steady light"); break;
                case 1: LP_PRINT(b, ">Pulse program%c", dirty_ ? '*' : ' '); break;
                case 2: LP_PRINT(b, ">Load program"); break;
                case 3: LP_PRINT(b, ">Save program"); break;
                case 5: LP_PRINT(b, ">Controls"); break;
                default: LP_PRINT(b, ">All lights off"); break;
            }
            break;
        case Screen::Steady:
            LP_PRINT(a, "Red   %3u%% LIVE", steady_.red);
            LP_PRINT(b, "White %3u%% LIVE", steady_.white);
            break;
        case Screen::Program:
            LP_PRINT(a, "Pulse program%c", dirty_ ? '*' : ' ');
            if (selection_ == 0) LP_PRINT(b, ">Start program");
            else if (selection_ == 1) LP_PRINT(b, ">Bg red %u%%", program_.background.red);
            else if (selection_ == 2) LP_PRINT(b, ">Bg white %u%%", program_.background.white);
            else if (selection_ == 3) LP_PRINT(b, ">Blocks %u", program_.blockCount);
            else if (selection_ == 4) {
                if (program_.endBackground) LP_PRINT(b, ">End: background"); else LP_PRINT(b, ">End: lights off");
            } else LP_PRINT(b, ">Edit block %u", selection_ - 4);
            break;
        case Screen::Block: {
            const Block& block = program_.blocks[block_];
            LP_PRINT(a, "Block %u of %u", block_ + 1, program_.blockCount);
            if (selection_ == 0) LP_PRINT(b, ">Red %u%%", block.pulse.red);
            else if (selection_ == 1) LP_PRINT(b, ">White %u%%", block.pulse.white);
            else if (selection_ < 4) {
                char value[17]; formatTime(value, selection_ == 2 ? block.onMs : block.gapMs);
                if (selection_ == 2) LP_PRINT(b, ">On %s", value); else LP_PRINT(b, ">Gap %s", value);
            } else if (selection_ == 4) LP_PRINT(b, ">Pulses %u", block.cycles);
            else LP_PRINT(b, ">Start program");
            break;
        }
        case Screen::Edit:
            if (editingLevel()) {
                const uint8_t step = step_ ? 10 : 1;
                if (editParent_ == Screen::Program) {
                    if (editSelection_ == 1) LP_PRINT(a, "Bg red step %u%%", step);
                    else LP_PRINT(a, "Bg wht step %u%%", step);
                } else {
                    if (editSelection_ == 0) LP_PRINT(a, "B%u red step %u%%", block_ + 1, step);
                    else LP_PRINT(a, "B%u wht step %u%%", block_ + 1, step);
                }
                LP_PRINT(b, "%u%% LIVE", unsigned(editValue_));
            } else if (editParent_ == Screen::Program) {
                if (editSelection_ == 3) { LP_PRINT(a, "Block count"); LP_PRINT(b, "%u  (1 to 4)", unsigned(editValue_)); }
                else { LP_PRINT(a, "After last pulse"); if (editValue_) LP_PRINT(b, "Background"); else LP_PRINT(b, "Lights off"); }
            } else if (editSelection_ == 4) {
                LP_PRINT(a, "Pulses step %u", step_ == 0 ? 1 : (step_ == 1 ? 10 : 100));
                LP_PRINT(b, "%u pulses", unsigned(editValue_));
            } else {
                char stepText[17], value[17];
                formatStep(stepText, timeStep(step_)); formatTime(value, editValue_);
                if (editSelection_ == 2) LP_PRINT(a, "On step %s", stepText);
                else LP_PRINT(a, "Gap step %s", stepText);
                LP_PRINT(b, "%s", value);
            }
            break;
        case Screen::Review:
            if (selection_ == 0) LP_PRINT(a, "%u blk %lu pls", program_.blockCount, static_cast<unsigned long>(totalCycles(program_)));
            else {
                const uint32_t seconds = (totalDurationMs(program_) + 999) / 1000;
                LP_PRINT(a, "%luh %lum %lus", static_cast<unsigned long>(seconds / 3600), static_cast<unsigned long>((seconds / 60) % 60), static_cast<unsigned long>(seconds % 60));
            }
            LP_PRINT(b, ">Start now");
            break;
        case Screen::Run: {
            const Phase phase = runner_.phase();
            if (runner_.active()) {
                LP_PRINT(a, "B%u/%u P%u/%u", runner_.blockIndex() + 1, runner_.program().blockCount, runner_.pulseIndex(), runner_.program().blocks[runner_.blockIndex()].cycles);
                if ((nowUs / 2000000UL) % 2 == 0) {
                    if (phase == Phase::Pulse) LP_PRINT(b, "PULSE  >Stop"); else LP_PRINT(b, "GAP    >Stop");
                } else {
                    char remaining[17]; formatTime(remaining, runner_.remainingMs(nowUs));
                    if (phase == Phase::Pulse) LP_PRINT(b, "PULSE %s", remaining); else LP_PRINT(b, "GAP %s", remaining);
                }
            } else {
                if (phase == Phase::TimingFault) LP_PRINT(a, "Timing fault OFF");
                else if (runner_.program().endBackground) LP_PRINT(a, "Done: background");
                else LP_PRINT(a, "Done: lights off");
                LP_PRINT(b, ">Finish / off");
            }
            break;
        }
        case Screen::Load:
        case Screen::Save:
            if (screen_ == Screen::Load) LP_PRINT(a, "Load program"); else LP_PRINT(a, "Save program");
            LP_PRINT(b, ">Slot %u", selection_ + 1);
            break;
        case Screen::ConfirmLoad:
            LP_PRINT(a, "Replace program?"); LP_PRINT(b, ">Load slot %u", slot_ + 1); break;
        case Screen::ConfirmSave:
            LP_PRINT(a, "Overwrite slot %u?", slot_ + 1); LP_PRINT(b, ">Save program"); break;
        case Screen::Message:
            if (message_ == 1) LP_PRINT(a, "Empty/bad slot");
            else if (message_ == 2) LP_PRINT(a, "Program saved");
            else LP_PRINT(a, "Save failed");
            LP_PRINT(b, ">Home");
            break;
        case Screen::Help:
            switch (selection_) {
                case 0: LP_PRINT(a, "Menus: left pick"); LP_PRINT(b, "Right press:OK"); break;
                case 1: LP_PRINT(a, "Edit: L=step"); LP_PRINT(b, "R=value OK=apply"); break;
                case 2: LP_PRINT(a, "Steady: L=red"); LP_PRINT(b, "R=white LIVE"); break;
                case 3: LP_PRINT(a, "Left press:Back"); LP_PRINT(b, "Right press:OK"); break;
                case 4: LP_PRINT(a, "Spin R: faster"); LP_PRINT(b, "Time / pulses"); break;
                default: LP_PRINT(a, "Run: R=Stop"); LP_PRINT(b, "L=Back and off"); break;
            }
            break;
    }
    pad(a); pad(b);
}
}
