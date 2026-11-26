#include <Controller.h>
#include <array>
#include <cstring>
#include <iostream>
#include <stdexcept>

using namespace lightpulse;

namespace {
struct Memory : ByteStore {
    std::array<uint8_t, 1024> bytes;
    Memory() { bytes.fill(0xff); }
    uint8_t read(uint16_t address) const override { return bytes.at(address); }
    void update(uint16_t address, uint8_t value) override { bytes.at(address) = value; }
};

void capture(const char* name, const Controller& c, uint32_t nowUs = 0) {
    char first[17], second[17];
    c.render(first, second, nowUs);
    if (strlen(first) != 16 || strlen(second) != 16) throw std::runtime_error("invalid LCD row");
    std::cout << name << '\t' << first << '\t' << second << '\n';
}
void pick(Controller& c, int8_t selection) { c.left(-100); c.left(selection); }
void field(Controller& c, int8_t selection) { pick(c, selection); c.enter(0); }
}

int main() {
    Memory memory;
    ProgramStore store(memory);
    Controller c(store);
    capture("home", c);
    c.enter(0); c.left(10); c.right(5); capture("steady", c);
    c.enter(0); capture("home_on", c);
    c.back(); pick(c, 1); capture("home_program", c); c.enter(0);
    capture("program", c);
    pick(c, 1); capture("background_red_menu", c); c.enter(0); capture("background_red", c); c.enter(0);
    field(c, 2); c.right(10); capture("background_white", c); c.enter(0);
    pick(c, 3); capture("blocks_menu", c); c.enter(0); capture("blocks_one", c); c.enter(0);
    field(c, 4); c.right(-1); capture("end_off", c); c.enter(0);
    pick(c, 5); capture("edit_block", c); c.enter(0);
    capture("block_red_menu", c);
    c.enter(0); c.right(5); capture("pulse_red", c); c.enter(0);
    field(c, 1); c.right(10); capture("pulse_white", c); c.enter(0);
    field(c, 2); capture("pulse_time", c); c.enter(0);
    field(c, 3); capture("gap_seconds", c);
    c.left(2); capture("gap_minute_step", c);
    c.right(5); capture("gap_five_minutes", c); c.enter(0);
    field(c, 4); capture("pulse_count", c); c.enter(0);
    capture("block_start", c); c.enter(0); capture("review", c);
    c.left(1); capture("duration", c); c.enter(0); capture("running_pulse", c);
    c.tick(100000); capture("gap_start", c, 100000);
    // cover both intervals of the former alternating stop/countdown display
    for (uint32_t now = 100000; now < 6100000; now += 100000) {
        c.tick(now);
        char a[17], b[17]; c.render(a, b, now);
        if (strncmp(b, "GAP ", 4) || strstr(b, "Stop")) throw std::runtime_error("countdown interrupted");
    }
    capture("running_gap", c, 6100000);
    c.back(); pick(c, 3); capture("home_save", c); c.enter(0);
    capture("save_slot", c); c.enter(0); capture("save_confirm", c);
    c.enter(0); capture("saved", c); c.enter(0);
    pick(c, 2); capture("home_load", c); c.enter(0); capture("load_slot", c);
    c.enter(0); capture("load_confirm", c); c.enter(0); capture("loaded", c);
    Program saved;
    if (!store.load(0, saved)) throw std::runtime_error("example save failed");
    Controller reboot(store);
    if (reboot.output() != Levels{} || !reboot.load(0) || reboot.program().blocks[0].gapMs != 300000)
        throw std::runtime_error("example did not survive controller restart");

    saved.blocks[0].cycles = 1;
    c.setProgram(saved); c.start(0); c.tick(100000); capture("done_off", c);
    c.back(); saved.endBackground = true;
    c.setProgram(saved); c.start(0); c.tick(100000); capture("done_background", c);
    c.back(); c.setProgram(saved); c.start(0); c.tick(106000); capture("timing_fault", c);
    c.back(); pick(c, 2); c.enter(0); c.left(3); c.enter(0); c.enter(0); capture("empty_slot", c);
    c.enter(0); pick(c, 5); c.enter(0); capture("controls", c);

    Program multi = defaultProgram();
    multi.background.white = 10;
    multi.blockCount = 2;
    multi.endBackground = false;
    multi.blocks[0].pulse.red = 25;
    multi.blocks[0].pulse.white = 10;
    multi.blocks[0].cycles = 3;
    multi.blocks[0].gapMs = 2000;
    multi.blocks[1].pulse.red = 50;
    multi.blocks[1].pulse.white = 10;
    multi.blocks[1].onMs = 1000;
    multi.blocks[1].gapMs = 5000;
    multi.blocks[1].cycles = 2;
    c.setProgram(multi); field(c, 3); capture("blocks_two", c); c.enter(0);
    pick(c, 6); capture("edit_block_two", c); c.enter(0); capture("block_two", c);
    pick(c, 5); c.enter(0); capture("multi_review", c); c.left(1); capture("multi_duration", c);
}
