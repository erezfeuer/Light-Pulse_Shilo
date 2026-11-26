#include <Controller.h>
#include <Input.h>
#include <OutputMapping.h>
#include <array>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace lightpulse;
#define CHECK(condition) do { if (!(condition)) throw std::runtime_error(std::string(__func__) + ":" + std::to_string(__LINE__) + " " #condition); } while (0)

struct PowerLoss {};
struct Memory : ByteStore {
    std::array<uint8_t, 1024> data;
    int allowed = -1;
    int writes = 0;
    Memory() { data.fill(0xFF); }
    uint8_t read(uint16_t at) const override { return data.at(at); }
    void update(uint16_t at, uint8_t value) override {
        if (allowed == 0) throw PowerLoss{};
        if (allowed > 0) --allowed;
        ++writes;
        data.at(at) = value;
    }
};
Levels levels(uint8_t red, uint8_t white) { Levels l; l.red = red; l.white = white; return l; }
Program example() {
    Program p = defaultProgram();
    p.background = levels(5, 30);
    p.blocks[0].pulse = levels(60, 30);
    p.blocks[0].onMs = 100;
    p.blocks[0].gapMs = 200;
    p.blocks[0].cycles = 3;
    return p;
}
bool same(const Program& a, const Program& b) {
    if (a.background != b.background || a.blockCount != b.blockCount || a.endBackground != b.endBackground) return false;
    for (uint8_t i = 0; i < kMaxBlocks; ++i) {
        const Block& x = a.blocks[i]; const Block& y = b.blocks[i];
        if (x.pulse != y.pulse || x.onMs != y.onMs || x.gapMs != y.gapMs || x.cycles != y.cycles) return false;
    }
    return true;
}
std::string row(const Controller& c, int index, uint32_t now = 0) {
    char a[17], b[17]; c.render(a, b, now);
    CHECK(strlen(a) == 16 && strlen(b) == 16);
    return index == 0 ? a : b;
}

void pulse_background_and_final_state() {
    Runner r; Program p = example();
    CHECK(r.output() == levels(0, 0));
    CHECK(r.start(p, 1000));
    CHECK(r.output() == levels(60, 30));
    r.tick(100999); CHECK(r.phase() == Phase::Pulse);
    r.tick(101000); CHECK(r.phase() == Phase::Gap); CHECK(r.output() == levels(5, 30));
    r.tick(301000); CHECK(r.phase() == Phase::Pulse); CHECK(r.pulseIndex() == 2);
    r.tick(401000); r.tick(601000); r.tick(701000);
    CHECK(r.phase() == Phase::Finished); CHECK(r.output() == p.background);
    CHECK(r.transitionCount() == 6); CHECK(totalDurationMs(p) == 700);
    r.stop(); CHECK(r.output() == levels(0, 0));
    p.endBackground = false; p.blocks[0].cycles = 1;
    CHECK(r.start(p, 0)); r.tick(100000);
    CHECK(r.phase() == Phase::Finished); CHECK(r.output() == levels(0, 0));
    CHECK(totalDurationMs(p) == 100);
}

void blocks_use_outgoing_gap() {
    Runner r; Program p = example();
    p.blockCount = 2; p.blocks[0].cycles = 1;
    p.blocks[1].pulse = levels(10, 80); p.blocks[1].cycles = 2;
    p.blocks[1].onMs = 500; p.blocks[1].gapMs = 1000;
    CHECK(r.start(p, 0)); r.tick(100000);
    CHECK(r.phase() == Phase::Gap && r.blockIndex() == 0);
    r.tick(300000); CHECK(r.blockIndex() == 1 && r.pulseIndex() == 1);
    CHECK(r.output() == levels(10, 80));
    r.tick(800000); r.tick(1800000); r.tick(2300000);
    CHECK(r.phase() == Phase::Finished);
    CHECK(totalDurationMs(p) == 2300 && totalCycles(p) == 3);
}

void zero_gap_and_snapshot() {
    Runner r; Program p = example(); p.blocks[0].gapMs = 0;
    CHECK(r.start(p, 0)); p.blocks[0].pulse.red = 99;
    CHECK(!r.start(p, 1)); CHECK(r.output().red == 60);
    r.tick(100000); CHECK(r.pulseIndex() == 2 && r.phase() == Phase::Pulse);
    r.tick(200000); CHECK(r.pulseIndex() == 3);
    r.tick(300000); CHECK(r.phase() == Phase::Finished);
    CHECK(totalDurationMs(p) == 300);
}

void timing_wrap_lateness_and_long_phases() {
    Runner r; Program p = example();
    uint32_t origin = 0xFFFFF000UL;
    CHECK(r.start(p, origin)); r.tick(origin + 99999);
    CHECK(r.phase() == Phase::Pulse && r.remainingMs(origin + 99000) == 1);
    r.tick(origin + 100000); CHECK(r.phase() == Phase::Gap);
    r.tick(origin + 300900); CHECK(r.phase() == Phase::Pulse && r.maxLatenessUs() == 900);
    CHECK(r.phaseStartedUs() == uint32_t(origin + 300000));
    r.tick(origin + 406000); CHECK(r.phase() == Phase::TimingFault && r.output() == levels(0, 0));
    p.blocks[0].onMs = kMaxTimeMs; p.blocks[0].gapMs = kMaxTimeMs; p.blocks[0].cycles = 2;
    CHECK(r.start(p, origin)); r.tick(origin + 3600000000UL);
    CHECK(r.phase() == Phase::Gap);
    origin += 3600000000UL; r.tick(origin + 3600000000UL);
    CHECK(r.phase() == Phase::Pulse && r.pulseIndex() == 2);
    origin += 3600000000UL; r.tick(origin + 3600000000UL);
    CHECK(r.phase() == Phase::Finished);
}

void maximum_program_and_no_count_overflow() {
    Program p = example(); p.blockCount = 4;
    for (auto& b : p.blocks) { b.cycles = 9999; b.onMs = 3600000; b.gapMs = 3600000; }
    CHECK(totalCycles(p) == 39996); CHECK(totalDurationMs(p) == 287967600000ULL);
    Runner r; CHECK(r.start(p, 0));
    uint32_t now = 0, pulses = 1;
    while (r.active()) {
        now += 3600000000UL; r.tick(now);
        if (r.phase() == Phase::Pulse) ++pulses;
    }
    CHECK(r.phase() == Phase::Finished && pulses == 39996);
    CHECK(r.maxLatenessUs() == 0);
}

void minimum_pulses_and_stops() {
    for (bool gap : {false, true}) {
        Program p = example(); p.blocks[0].onMs = 10; p.blocks[0].gapMs = 10;
        Runner r; CHECK(r.start(p, 0)); if (gap) r.tick(10000);
        r.stop(); CHECK(!r.active() && r.output() == levels(0, 0));
        r.tick(30000); CHECK(r.phase() == Phase::Stopped);
    }
    Program p = example(); p.blocks[0].onMs = 10; p.blocks[0].cycles = 1;
    Runner r; CHECK(r.start(p, 0)); r.tick(10000); CHECK(r.phase() == Phase::Finished);
}

void invalid_parameters_rejected() {
    const Program good = example(); Runner r;
    for (int invalid = 0; invalid < 9; ++invalid) {
        Program p = good;
        switch (invalid) {
            case 0: p.blockCount = 0; break;
            case 1: p.blockCount = 5; break;
            case 2: p.background.red = 101; break;
            case 3: p.blocks[0].pulse.white = 101; break;
            case 4: p.blocks[0].onMs = 9; break;
            case 5: p.blocks[0].onMs = 3600001; break;
            case 6: p.blocks[0].gapMs = 9; break;
            case 7: p.blocks[0].cycles = 0; break;
            case 8: p.blocks[3].cycles = 10000; break;
        }
        CHECK(!validProgram(p)); CHECK(!r.start(p, 0)); CHECK(r.output() == levels(0, 0));
    }
}

void storage_round_trip_and_isolation() {
    Memory memory; ProgramStore store(memory); Program p = example(), loaded;
    CHECK(!store.load(0, loaded));
    for (uint8_t slot = 0; slot < kSlots; ++slot) {
        p.background.red = slot; p.blockCount = slot + 1;
        p.blocks[3].onMs = 3600000; p.blocks[3].cycles = 9999;
        CHECK(store.save(slot, p)); CHECK(store.load(slot, loaded)); CHECK(same(p, loaded));
    }
    for (uint8_t slot = 0; slot < kSlots; ++slot) {
        CHECK(store.load(slot, loaded)); CHECK(loaded.background.red == slot && loaded.blockCount == slot + 1);
    }
    CHECK(!store.save(4, p) && !store.load(4, loaded));
    p.background.red = 101; CHECK(!store.save(0, p));
    for (size_t i = ProgramStore::kBytesUsed; i < memory.data.size(); ++i) CHECK(memory.data[i] == 0xFF);
}

void storage_corruption_falls_back() {
    Memory memory; ProgramStore store(memory); Program old = example(), next = old, loaded;
    next.background.red = 40;
    CHECK(store.save(0, old)); CHECK(store.save(0, next));
    CHECK(store.load(0, loaded) && same(loaded, next));
    memory.data[64 + 20] ^= 1;
    CHECK(store.load(0, loaded) && same(loaded, old));
    memory.data[2] = 2;
    CHECK(!store.load(0, loaded));
}

void storage_power_loss_every_byte() {
    Program old = example(), next = old, loaded; next.blocks[0].cycles = 50;
    Memory baseline; ProgramStore first(baseline);
    CHECK(first.save(0, old)); CHECK(first.save(0, old));
    for (int writes = 0; writes <= 64; ++writes) {
        Memory interrupted = baseline; interrupted.allowed = writes;
        ProgramStore store(interrupted);
        try { store.save(0, next); } catch (PowerLoss&) {}
        CHECK(store.load(0, loaded));
        CHECK(same(loaded, writes < 64 ? old : next));
    }
    for (int writes = 0; writes < 64; ++writes) {
        Memory blank; blank.allowed = writes; ProgramStore store(blank);
        try { store.save(0, next); } catch (PowerLoss&) {}
        CHECK(!store.load(0, loaded));
    }
}

void selectItem(Controller& c, int8_t item) {
    c.left(-100); c.left(item);
}

void changeField(Controller& c, uint8_t item, int8_t delta, int8_t step = 0) {
    selectItem(c, item); c.enter(0); CHECK(c.screen() == Screen::Edit);
    c.left(step); c.right(delta); c.enter(0);
}

void menu_steady_and_hints() {
    Memory memory; ProgramStore store(memory); Controller c(store);
    CHECK(c.output() == levels(0, 0)); CHECK(row(c, 1).find("Steady") != std::string::npos);
    c.enter(0); c.left(10); CHECK(c.output() == levels(10, 0));
    c.right(5); CHECK(c.output() == levels(10, 5));
    CHECK(row(c, 0).find("Red    10% LIVE") != std::string::npos);
    CHECK(row(c, 1).find("White   5% LIVE") != std::string::npos);
    c.enter(0); CHECK(c.screen() == Screen::Home && c.output() == levels(10, 5));
    CHECK(row(c, 0).find("ON ") == 0);
    c.left(1); CHECK(c.output() == levels(10, 5));
    c.enter(0); CHECK(c.screen() == Screen::Program && c.output() == levels(0, 0));
    c.back(); selectItem(c, 0); c.enter(0); CHECK(c.output() == levels(10, 5));
    c.back(); CHECK(c.output() == levels(0, 0));
    c.left(5); c.enter(0); CHECK(c.screen() == Screen::Help);
    for (int i = 0; i < 6; ++i) { CHECK(row(c, 0).size() == 16); c.left(1); }
}

void menu_edit_review_run_and_lock() {
    Memory memory; ProgramStore store(memory); Controller c(store);
    c.left(1); c.enter(0); CHECK(c.screen() == Screen::Program);
    changeField(c, 1, 5); changeField(c, 2, 10);
    changeField(c, 3, 1); CHECK(c.program().blockCount == 2);
    selectItem(c, 5); c.enter(0); CHECK(c.screen() == Screen::Block);
    changeField(c, 0, 10);
    selectItem(c, 2); c.enter(0); c.right(5);
    CHECK(c.program().blocks[0].onMs == 100);
    CHECK(row(c, 1).find("150ms") != std::string::npos);
    c.left(1); c.right(1); c.enter(0); CHECK(c.program().blocks[0].onMs == 200);
    CHECK(c.screen() == Screen::Block && c.output() == levels(0, 0));
    c.back(); selectItem(c, 0); c.enter(0); CHECK(c.screen() == Screen::Review);
    c.left(1); CHECK(row(c, 0).find("s") != std::string::npos);
    c.enter(0); CHECK(c.runner().active()); CHECK(c.output() == levels(30, 0));
    const Program snapshot = c.program(); c.left(5); c.right(10);
    CHECK(same(c.program(), snapshot)); CHECK(!c.setProgram(example())); CHECK(!c.setSteady(levels(5, 5)));
    CHECK(!c.save(0) && !c.load(0));
    c.tick(200000); CHECK(c.output() == levels(5, 10));
    c.enter(200010); CHECK(c.output() == levels(0, 0) && c.screen() == Screen::Home);
}

void menu_save_load_confirmations() {
    Memory memory; ProgramStore store(memory); Controller c(store);
    c.left(3); c.enter(0); c.enter(0); CHECK(c.screen() == Screen::ConfirmSave);
    CHECK(memory.writes == 0); c.back(); CHECK(memory.writes == 0);
    c.enter(0); c.enter(0); CHECK(memory.writes == 64 && !c.dirty());
    CHECK(row(c, 0).find("saved") != std::string::npos);
    c.enter(0); Program other = example(); CHECK(c.setProgram(other)); CHECK(c.dirty());
    c.back(); selectItem(c, 2); c.enter(0); c.enter(0); c.back(); CHECK(same(c.program(), other));
    c.enter(0); c.enter(0); CHECK(same(c.program(), defaultProgram()) && !c.dirty());
    CHECK(c.screen() == Screen::Program);
    c.back(); selectItem(c, 2); c.enter(0); c.left(1); c.enter(0); c.enter(0);
    CHECK(row(c, 0).find("Empty") != std::string::npos);
}

void menu_completion_and_maximum_rendering() {
    Memory memory; ProgramStore store(memory); Controller c(store); Program p = example();
    p.blocks[0].cycles = 1; CHECK(c.setProgram(p)); CHECK(c.start(0)); c.tick(100000);
    CHECK(c.output() == p.background && c.locked()); CHECK(row(c, 0).find("background") != std::string::npos);
    c.back(); CHECK(c.output() == levels(0, 0));
    p.blockCount = 4;
    for (auto& b : p.blocks) { b.pulse = levels(100, 100); b.onMs = 3600000; b.gapMs = 3600000; b.cycles = 9999; }
    CHECK(c.setProgram(p)); c.enter(0); row(c, 0); c.left(1); row(c, 0); c.back();
    for (int block = 0; block < 4; ++block) {
        selectItem(c, 5 + block); c.enter(0);
        for (int field = 0; field < 5; ++field) {
            selectItem(c, field); row(c, 0); row(c, 1); c.enter(0);
            CHECK(c.screen() == Screen::Edit);
            c.left(100); row(c, 0); row(c, 1); c.back();
            CHECK(c.screen() == Screen::Block);
        }
        c.back(); CHECK(c.screen() == Screen::Program);
    }
    CHECK(c.start(0)); row(c, 0); c.tick(3600005001UL);
    CHECK(row(c, 0).find("Timing fault") != std::string::npos && c.output() == levels(0, 0));
}

void live_preview_accept_and_cancel() {
    Memory memory; ProgramStore store(memory); Controller c(store);
    CHECK(c.setProgram(example())); CHECK(c.save(0)); CHECK(!c.dirty());
    selectItem(c, 1); c.enter(0); CHECK(c.output() == levels(5, 30));
    c.right(10); CHECK(c.output() == levels(15, 30));
    CHECK(c.program().background == levels(5, 30));
    CHECK(row(c, 1).find("LIVE") != std::string::npos);
    c.back(); CHECK(c.output() == levels(0, 0) && !c.dirty());
    CHECK(c.program().background == levels(5, 30));
    c.enter(0); c.right(10); c.enter(0);
    CHECK(c.program().background == levels(15, 30) && c.dirty());
    CHECK(c.output() == levels(0, 0) && c.screen() == Screen::Program);
    selectItem(c, 5); c.enter(0); c.enter(0);
    CHECK(c.output() == levels(60, 30));
    c.left(1); CHECK(c.output() == levels(60, 30));
    c.right(10); CHECK(c.output() == levels(100, 30));
    c.back(); CHECK(c.program().blocks[0].pulse == levels(60, 30));
    CHECK(c.output() == levels(0, 0));
    changeField(c, 1, -10); CHECK(c.program().blocks[0].pulse == levels(60, 20));
    CHECK(memory.writes == 64);
}

void scale_selection_is_separate_from_confirmation() {
    Memory memory; ProgramStore store(memory); Controller c(store);
    CHECK(c.setProgram(example())); selectItem(c, 5); c.enter(0);
    selectItem(c, 2); c.enter(0); c.left(4);
    CHECK(row(c, 0).find("step 1m") != std::string::npos);
    c.right(2); CHECK(c.program().blocks[0].onMs == 100);
    CHECK(row(c, 1).find("2m00.00s") != std::string::npos);
    c.back(); CHECK(c.program().blocks[0].onMs == 100 && c.screen() == Screen::Block);
    c.enter(0); c.left(4); c.right(100); c.enter(0);
    CHECK(c.program().blocks[0].onMs == 3600000 && c.screen() == Screen::Block);
    selectItem(c, 4); c.enter(0); c.left(2); c.right(20); c.enter(0);
    CHECK(c.program().blocks[0].cycles == 2003);
    selectItem(c, 4); c.enter(0); c.left(2); c.right(-100); c.enter(0); CHECK(c.program().blocks[0].cycles == 1);
    selectItem(c, 3); c.enter(0); c.left(4); c.right(-100); c.enter(0);
    CHECK(c.program().blocks[0].gapMs == 0 && validProgram(c.program()));
}

void steady_confirm_back_and_restart() {
    Memory memory; ProgramStore store(memory); Controller c(store);
    c.enter(0); c.left(100); c.right(100); c.enter(0);
    CHECK(c.output() == levels(100, 100));
    c.back(); CHECK(c.output() == levels(0, 0));
    c.enter(0); CHECK(c.output() == levels(100, 100));
    c.left(-100); c.right(-100); CHECK(c.output() == levels(0, 0));
    c.left(10); c.enter(0); selectItem(c, 4); c.enter(0);
    CHECK(c.output() == levels(0, 0));
    Controller reboot(store); CHECK(reboot.output() == levels(0, 0));
    reboot.enter(0); CHECK(reboot.output() == levels(0, 0));
}

void five_minute_gap_and_explicit_start() {
    Memory memory; ProgramStore store(memory); Controller c(store);
    c.left(1); c.enter(0);
    CHECK(row(c, 1).find(">Start program") == 0);
    selectItem(c, 5); c.enter(0); selectItem(c, 3); c.enter(0);
    CHECK(row(c, 0).find("Gap step 1s") == 0);
    c.left(2); CHECK(row(c, 0).find("Gap step 1m") == 0);
    // changing the scale alone preserves the original two seconds
    CHECK(row(c, 1).find("2.00s") == 0);
    for (uint32_t t = 0; t < 1000; t += 200) c.rightAt(1, t);
    CHECK(row(c, 1).find("5m00.00s") == 0);
    CHECK(c.program().blocks[0].gapMs == 2000);
    c.enter(0); CHECK(c.program().blocks[0].gapMs == 300000);
    c.enter(0); CHECK(row(c, 0).find("Gap step 1m") == 0);
    c.left(-2); c.right(-1); CHECK(row(c, 1).find("4m59.00s") == 0);
    c.back(); CHECK(c.program().blocks[0].gapMs == 300000);
    selectItem(c, 4); c.enter(0); c.right(2); c.enter(0);
    CHECK(c.screen() == Screen::Block && row(c, 1).find(">Start program") == 0);
    CHECK(!c.runner().active() && c.output() == levels(0, 0));
    c.enter(0); CHECK(c.screen() == Screen::Review);
    CHECK(row(c, 1).find(">Start now") == 0 && !c.runner().active());
    c.back(); CHECK(c.screen() == Screen::Block && row(c, 1).find(">Start program") == 0);
    c.enter(0); c.enter(1000); CHECK(c.runner().active());
    CHECK(c.runner().program().blocks[0].cycles == 12);
    c.back(); CHECK(c.output() == levels(0, 0));
}

void acceleration_precision_pause_reversal_and_wrap() {
    EncoderAcceleration acceleration;
    CHECK(acceleration.sample(1, 0) == 1);
    CHECK(acceleration.sample(1, 50) == 1);
    CHECK(acceleration.sample(1, 100) == 10);
    CHECK(acceleration.sample(1, 150) == 10);
    CHECK(acceleration.sample(1, 200) == 10);
    CHECK(acceleration.sample(1, 250) == 100);
    CHECK(acceleration.sample(1, 350) == 10);
    CHECK(acceleration.sample(1, 550) == 1);
    CHECK(acceleration.sample(-1, 560) == 1);
    CHECK(acceleration.sample(-1, 570) == 1);
    CHECK(acceleration.sample(-1, 580) == 10);
    acceleration.reset(); CHECK(acceleration.sample(-1, 590) == 1);
    acceleration.reset(); CHECK(acceleration.sample(1, 0xFFFFFFE0UL) == 1);
    CHECK(acceleration.sample(1, 0xFFFFFFF0UL) == 1);
    CHECK(acceleration.sample(1, 10) == 10);
}

void accelerated_edits_limits_and_context_reset() {
    Memory memory; ProgramStore store(memory); Controller c(store);
    c.left(1); c.enter(0); selectItem(c, 5); c.enter(0);
    selectItem(c, 4); c.enter(0);
    for (uint32_t t = 0; t <= 250; t += 50) c.rightAt(1, t);
    CHECK(row(c, 1).find("142 pulses") == 0);
    c.rightAt(-1, 260); CHECK(row(c, 1).find("141 pulses") == 0);
    c.rightAt(1, 500); CHECK(row(c, 1).find("142 pulses") == 0);
    c.left(1); c.rightAt(1, 510); CHECK(row(c, 1).find("152 pulses") == 0);
    c.back(); CHECK(c.program().blocks[0].cycles == 10);
    c.enter(0); c.rightAt(1, 520); CHECK(row(c, 1).find("11 pulses") == 0);
    c.left(2);
    for (uint32_t t = 600; t <= 850; t += 50) c.rightAt(1, t);
    c.enter(0); CHECK(c.program().blocks[0].cycles == kMaxCycles);
    selectItem(c, 4); c.enter(0); c.left(2);
    for (uint32_t t = 1000; t <= 1250; t += 50) c.rightAt(-1, t);
    c.enter(0); CHECK(c.program().blocks[0].cycles == 1);
    selectItem(c, 3); c.enter(0); c.left(2);
    for (uint32_t t = 1400; t <= 1650; t += 50) c.rightAt(127, t);
    c.enter(0); CHECK(c.program().blocks[0].gapMs == kMaxTimeMs);
    c.enter(0);
    for (uint32_t t = 1800; t <= 2050; t += 50) c.rightAt(-127, t);
    c.enter(0); CHECK(c.program().blocks[0].gapMs == 0);
    selectItem(c, 2); c.enter(0);
    for (uint32_t t = 2200; t <= 2450; t += 50) c.rightAt(-127, t);
    c.enter(0); CHECK(c.program().blocks[0].onMs == kMinPulseMs);
    // rapid right turns cannot select menu actions or accelerate live light levels
    c.back(); selectItem(c, 0);
    for (uint32_t t = 2600; t <= 2850; t += 50) c.rightAt(1, t);
    CHECK(row(c, 1).find(">Start program") == 0 && !c.runner().active());
    c.back(); selectItem(c, 0); c.enter(0);
    for (uint32_t t = 3000; t <= 3250; t += 50) c.rightAt(1, t);
    CHECK(c.output() == levels(0, 6));
}

void encoder_bounce_reversal_and_invalid_transitions() {
    Encoder e; e.begin(0); int count = 0;
    for (uint8_t s : {1, 0, 1, 3, 2, 0}) count += e.sample(s);
    CHECK(count == 1);
    for (uint8_t s : {2, 3, 1, 0}) count += e.sample(s);
    CHECK(count == 0);
    e.begin(0); CHECK(e.sample(1) == 0); CHECK(e.sample(2) == 0);
    CHECK(e.sample(0) == 0);
    e.begin(3); count = 0;
    for (uint8_t s : {2, 0, 1, 3}) count += e.sample(s);
    CHECK(count == 1);
}

void button_debounce_hold_and_wrap() {
    Button b; b.begin(false, 0);
    CHECK(!b.sample(true, 10)); CHECK(!b.sample(false, 15)); CHECK(!b.sample(true, 19));
    CHECK(!b.sample(true, 38)); CHECK(b.sample(true, 39)); CHECK(!b.sample(true, 1000));
    CHECK(!b.sample(false, 1001)); CHECK(!b.sample(false, 1021));
    b.begin(true, 0); CHECK(!b.sample(true, 1000));
    b.begin(false, 0xFFFFFFF0UL); CHECK(!b.sample(true, 0xFFFFFFF1UL)); CHECK(b.sample(true, 5));
}

void installed_output_ranges() {
    CHECK(pwmCompare(0, kWhiteMaxDuty) == 0);
    CHECK(pwmCompare(100, kWhiteMaxDuty) == 100);
    CHECK(pwmCompare(100, kRedMaxDuty) == 255);
    CHECK(pwmCompare(50, kRedMaxDuty) == 127);
    for (uint8_t level = 0; level <= 100; ++level) {
        CHECK(pwmCompare(level, kWhiteMaxDuty) == level);
        CHECK(pwmCompare(level, kRedMaxDuty) == uint16_t(level) * 255 / 100);
    }
}

int main() {
    const struct { const char* name; void (*run)(); } tests[] = {
#define TEST(name) {#name, name}
        TEST(pulse_background_and_final_state), TEST(blocks_use_outgoing_gap), TEST(zero_gap_and_snapshot),
        TEST(timing_wrap_lateness_and_long_phases), TEST(maximum_program_and_no_count_overflow),
        TEST(minimum_pulses_and_stops), TEST(invalid_parameters_rejected), TEST(storage_round_trip_and_isolation),
        TEST(storage_corruption_falls_back), TEST(storage_power_loss_every_byte), TEST(menu_steady_and_hints),
        TEST(menu_edit_review_run_and_lock), TEST(menu_save_load_confirmations), TEST(menu_completion_and_maximum_rendering),
        TEST(encoder_bounce_reversal_and_invalid_transitions), TEST(button_debounce_hold_and_wrap),
        TEST(installed_output_ranges), TEST(live_preview_accept_and_cancel),
        TEST(scale_selection_is_separate_from_confirmation), TEST(steady_confirm_back_and_restart),
        TEST(five_minute_gap_and_explicit_start), TEST(acceleration_precision_pause_reversal_and_wrap),
        TEST(accelerated_edits_limits_and_context_reset)
    };
    for (const auto& test : tests) {
        try { test.run(); std::cout << "PASS " << test.name << '\n'; }
        catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; return 1; }
    }
    std::cout << sizeof(tests) / sizeof(tests[0]) << " test groups passed\n";
}
