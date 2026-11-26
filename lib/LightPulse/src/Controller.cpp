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
}

uint8_t Controller::itemCount() const {
    switch (screen_) {
        case Screen::Home: return 6;
        case Screen::Help: return 4;
        case Screen::Steady: return 4;
        case Screen::Program: return 6 + program_.blockCount;
        case Screen::Block: return 6;
        case Screen::Load:
        case Screen::Save: return kSlots + 1;
        case Screen::Review: return 2;
        default: return 1;
    }
}

void Controller::left(int8_t steps) {
    if (locked()) return;
    selection_ = changed(selection_, steps, 1, 0, itemCount() - 1);
    step_ = 0;
}

void Controller::right(int8_t steps) {
    if (locked()) return;
    edit(steps);
}

void Controller::edit(int8_t steps) {
    if (screen_ == Screen::Steady && selection_ < 2) {
        uint8_t& level = selection_ == 0 ? steady_.red : steady_.white;
        level = changed(level, steps, step_ ? 10 : 1, 0, 100);
    } else if (screen_ == Screen::Program) {
        if (selection_ == 1 || selection_ == 2) {
            uint8_t& level = selection_ == 1 ? program_.background.red : program_.background.white;
            level = changed(level, steps, step_ ? 10 : 1, 0, 100);
        } else if (selection_ == 3) {
            program_.blockCount = changed(program_.blockCount, steps, 1, 1, kMaxBlocks);
        } else if (selection_ == 4) {
            if (steps) program_.endBackground = steps > 0;
        } else return;
        dirty_ = true;
    } else if (screen_ == Screen::Block) {
        Block& b = program_.blocks[block_];
        switch (selection_) {
            case 0: b.pulse.red = changed(b.pulse.red, steps, step_ ? 10 : 1, 0, 100); break;
            case 1: b.pulse.white = changed(b.pulse.white, steps, step_ ? 10 : 1, 0, 100); break;
            case 2: b.onMs = changed(b.onMs, steps, timeStep(step_), kMinPulseMs, kMaxTimeMs); break;
            case 3:
                b.gapMs = changed(b.gapMs, steps, timeStep(step_), 0, kMaxTimeMs);
                if (b.gapMs > 0 && b.gapMs < kMinPulseMs) b.gapMs = steps < 0 ? 0 : kMinPulseMs;
                break;
            case 4: b.cycles = changed(b.cycles, steps, step_ == 0 ? 1 : (step_ == 1 ? 10 : 100), 1, kMaxCycles); break;
            default: return;
        }
        dirty_ = true;
    }
}

void Controller::cycleStep() {
    uint8_t count = 2;
    if (screen_ == Screen::Block) {
        if (selection_ == 2 || selection_ == 3) count = 5;
        if (selection_ == 4) count = 3;
    }
    step_ = (step_ + 1) % count;
}

void Controller::back() {
    if (locked()) { allOff(); return; }
    if (screen_ == Screen::Block || screen_ == Screen::Review) go(Screen::Program);
    else if (screen_ == Screen::ConfirmLoad) go(Screen::Load);
    else if (screen_ == Screen::ConfirmSave) go(Screen::Save);
    else { steadyOn_ = false; go(Screen::Home); }
}

void Controller::enter(uint32_t nowUs) {
    if (locked()) { allOff(); return; }
    switch (screen_) {
        case Screen::Home:
            switch (selection_) {
                case 0: go(Screen::Steady); break;
                case 1: go(Screen::Program); break;
                case 2: go(Screen::Load); break;
                case 3: go(Screen::Save); break;
                case 5: go(Screen::Help); break;
                default: allOff(); break;
            }
            break;
        case Screen::Steady:
            if (selection_ < 2) cycleStep();
            else if (selection_ == 2) steadyOn_ = !steadyOn_;
            else back();
            break;
        case Screen::Program:
            if (selection_ == 0) go(Screen::Review);
            else if (selection_ <= 2) cycleStep();
            else if (selection_ >= 5 && selection_ < 5 + program_.blockCount) {
                block_ = selection_ - 5;
                go(Screen::Block);
            } else if (selection_ == 5 + program_.blockCount) back();
            break;
        case Screen::Block:
            if (selection_ == 5) back(); else cycleStep();
            break;
        case Screen::Review: start(nowUs); break;
        case Screen::Load:
        case Screen::Save:
            if (selection_ == kSlots) back();
            else {
                slot_ = selection_;
                go(screen_ == Screen::Load ? Screen::ConfirmLoad : Screen::ConfirmSave);
            }
            break;
        case Screen::ConfirmLoad:
            message_ = load(slot_) ? 0 : 1;
            go(Screen::Message);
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
    // prevent an old cursor from pointing past the end of a shorter program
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
    if (screen_ == Screen::Steady && steadyOn_) return steady_;
    return Levels{};
}

void Controller::render(char (&a)[17], char (&b)[17], uint32_t nowUs) const {
    a[0] = b[0] = '\0';
    switch (screen_) {
        case Screen::Home:
            LP_PRINT(a, "OFF L:pick R:OK");
            switch (selection_) {
                case 0: LP_PRINT(b, ">Steady light"); break;
                case 1: LP_PRINT(b, ">Pulse program%c", dirty_ ? '*' : ' '); break;
                case 2: LP_PRINT(b, ">Load program"); break;
                case 3: LP_PRINT(b, ">Save program"); break;
                case 5: LP_PRINT(b, ">Knob help"); break;
                default: LP_PRINT(b, ">All lights off"); break;
            }
            break;
        case Screen::Steady:
            if (selection_ < 2) {
                if (selection_ == 0) LP_PRINT(a, "Steady %s:Red", steadyOn_ ? "ON" : "OFF");
                else LP_PRINT(a, "Steady %s:White", steadyOn_ ? "ON" : "OFF");
                LP_PRINT(b, "%u%% +%u%% R:step", selection_ == 0 ? steady_.red : steady_.white, step_ ? 10 : 1);
            } else if (selection_ == 2) {
                LP_PRINT(a, "Steady light");
                if (steadyOn_) LP_PRINT(b, ">Turn OFF"); else LP_PRINT(b, ">Turn ON");
            } else { LP_PRINT(a, "Steady light"); LP_PRINT(b, ">Back / off"); }
            break;
        case Screen::Program:
            LP_PRINT(a, "Program%c", dirty_ ? '*' : ' ');
            if (selection_ == 0) LP_PRINT(b, ">Review & run");
            else if (selection_ <= 2) {
                if (selection_ == 1) LP_PRINT(a, "Background red"); else LP_PRINT(a, "Background white");
                LP_PRINT(b, "%u%% +%u%% R:step", selection_ == 1 ? program_.background.red : program_.background.white, step_ ? 10 : 1);
            } else if (selection_ == 3) { LP_PRINT(a, "Number of blocks"); LP_PRINT(b, "%u  (1 to 4)", program_.blockCount); }
            else if (selection_ == 4) {
                LP_PRINT(a, "After last pulse");
                if (program_.endBackground) LP_PRINT(b, "Background light"); else LP_PRINT(b, "Lights off");
            } else if (selection_ < 5 + program_.blockCount) LP_PRINT(b, ">Edit block %u", selection_ - 4);
            else LP_PRINT(b, ">Back");
            break;
        case Screen::Block: {
            const Block& block = program_.blocks[block_];
            if (selection_ < 2) {
                if (selection_ == 0) LP_PRINT(a, "B%u Pulse red", block_ + 1); else LP_PRINT(a, "B%u Pulse white", block_ + 1);
                LP_PRINT(b, "%u%% +%u%% R:step", selection_ == 0 ? block.pulse.red : block.pulse.white, step_ ? 10 : 1);
            } else if (selection_ < 4) {
                char stepText[17];
                formatTime(stepText, timeStep(step_));
                if (selection_ == 2) LP_PRINT(a, "B%u On +%s", block_ + 1, stepText);
                else LP_PRINT(a, "B%u Gap +%s", block_ + 1, stepText);
                char value[17];
                formatTime(value, selection_ == 2 ? block.onMs : block.gapMs);
                LP_PRINT(b, "%s R:step", value);
            } else if (selection_ == 4) {
                LP_PRINT(a, "B%u Pulse count", block_ + 1);
                LP_PRINT(b, "%u +%u R:step", block.cycles, step_ == 0 ? 1 : (step_ == 1 ? 10 : 100));
            } else { LP_PRINT(a, "Block %u", block_ + 1); LP_PRINT(b, ">Back"); }
            break;
        }
        case Screen::Review:
            if (selection_ == 0) LP_PRINT(a, "%u blocks %lupls", program_.blockCount, static_cast<unsigned long>(totalCycles(program_)));
            else {
                const uint32_t seconds = (totalDurationMs(program_) + 999) / 1000;
                LP_PRINT(a, "%luh %lum %lus", static_cast<unsigned long>(seconds / 3600), static_cast<unsigned long>((seconds / 60) % 60), static_cast<unsigned long>(seconds % 60));
            }
            LP_PRINT(b, "R:Start L:Back");
            break;
        case Screen::Run: {
            const Phase phase = runner_.phase();
            if (runner_.active()) {
                LP_PRINT(a, "B%u/%u P%u/%u", runner_.blockIndex() + 1, runner_.program().blockCount, runner_.pulseIndex(), runner_.program().blocks[runner_.blockIndex()].cycles);
                // alternate a stop reminder with time remaining, without changing output
                if ((nowUs / 2000000UL) % 2 == 0) {
                    if (phase == Phase::Pulse) LP_PRINT(b, "PULSE press=STOP"); else LP_PRINT(b, "BG    press=STOP");
                } else {
                    char remaining[17]; formatTime(remaining, runner_.remainingMs(nowUs));
                    if (phase == Phase::Pulse) LP_PRINT(b, "PULSE %s", remaining); else LP_PRINT(b, "BG %s", remaining);
                }
            } else {
                if (phase == Phase::TimingFault) LP_PRINT(a, "Timing fault OFF");
                else if (runner_.program().endBackground) LP_PRINT(a, "Done: background");
                else LP_PRINT(a, "Done: lights off");
                LP_PRINT(b, "Press: off/home");
            }
            break;
        }
        case Screen::Load:
        case Screen::Save:
            if (screen_ == Screen::Load) LP_PRINT(a, "Load program"); else LP_PRINT(a, "Save program");
            if (selection_ == kSlots) LP_PRINT(b, ">Back"); else LP_PRINT(b, ">Slot %u", selection_ + 1);
            break;
        case Screen::ConfirmLoad:
            LP_PRINT(a, "Load %u? replace", slot_ + 1); LP_PRINT(b, "R:Load L:Cancel"); break;
        case Screen::ConfirmSave:
            LP_PRINT(a, "Save %u? replace", slot_ + 1); LP_PRINT(b, "R:Save L:Cancel"); break;
        case Screen::Message:
            if (message_ == 0) LP_PRINT(a, "Program loaded");
            else if (message_ == 1) LP_PRINT(a, "Empty/bad slot");
            else if (message_ == 2) LP_PRINT(a, "Program saved");
            else LP_PRINT(a, "Save failed");
            LP_PRINT(b, "Press to return");
            break;
        case Screen::Help:
            switch (selection_) {
                case 0: LP_PRINT(a, "Turn left:choose"); LP_PRINT(b, "Turn right:edit"); break;
                case 1: LP_PRINT(a, "Press left:back"); LP_PRINT(b, "Press right:OK"); break;
                case 2: LP_PRINT(a, "On a value:"); LP_PRINT(b, "R press:step size"); break;
                default: LP_PRINT(a, "During a run:"); LP_PRINT(b, "Either press:OFF"); break;
            }
            break;
    }
    pad(a); pad(b);
}
}
