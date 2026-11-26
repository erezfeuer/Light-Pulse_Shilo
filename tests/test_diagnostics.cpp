#include "Hardware.h"
#include <array>
#include <iostream>
#include <stdexcept>

using namespace lightpulse;
#define CHECK(condition) do { if (!(condition)) throw std::runtime_error(std::to_string(__LINE__) + " " #condition); } while (0)
FakeSerial Serial;
uint32_t clockUs = 0;
Levels pins;
unsigned long micros() { return clockUs; }
void applyLight(Levels l) { pins = l; }
struct Memory : ByteStore {
    std::array<uint8_t, 1024> bytes;
    Memory() { bytes.fill(0xFF); }
    uint8_t read(uint16_t at) const override { return bytes.at(at); }
    void update(uint16_t at, uint8_t value) override { bytes.at(at) = value; }
};

void loop(Controller& c, int times = 50) {
    for (int i = 0; i < times; ++i) {
        c.tick(clockUs); applyLight(c.output()); pollDiagnostics(c);
        c.tick(clockUs); applyLight(c.output()); clockUs += 50;
    }
}
std::string send(Controller& c, const std::string& command) {
    Serial.tx.clear();
    for (char ch : command + "\n") Serial.rx.push_back(ch);
    loop(c);
    return Serial.tx;
}
int main() {
    Memory memory; ProgramStore store(memory); Controller c(store);
    beginDiagnostics(); loop(c);
    CHECK(Serial.tx.find("diagnostic v1") != std::string::npos);
    CHECK(send(c, "stop").find("OK") != std::string::npos);
    CHECK(send(c, "start").find("E ") != std::string::npos);
    CHECK(send(c, "stop").find("OK") != std::string::npos);
    CHECK(send(c, "bg 5 30").find("OK") != std::string::npos);
    CHECK(send(c, "blocks 2").find("OK") != std::string::npos);
    CHECK(send(c, "block 1 60 30 100 200 3").find("OK") != std::string::npos);
    CHECK(c.program().blocks[0].onMs == 100 && c.program().background.white == 30);
    CHECK(send(c, "block 2 40 30 500 1000 2").find("OK") != std::string::npos);
    const Program before = c.program();
    for (const char* invalid : {"bg 256 0", "bg -1 0", "bg 1 2 3", "bg 1", "bg 99999999999999999999 0", "block 1 20 0 1 200 2", "blocks 256", "end 2", "save 0", "r 256", "r 1x", "r 1 2", "start extra"})
        CHECK(send(c, invalid).find("ERR") != std::string::npos);
    CHECK(c.program().background == before.background);
    CHECK(send(c, std::string(200, 'x')).find("ERR") != std::string::npos);
    CHECK(send(c, "screen").find("LCD|") != std::string::npos);
    CHECK(send(c, "save 1").find("OK") != std::string::npos);
    CHECK(send(c, "bg 0 0").find("OK") != std::string::npos);
    CHECK(send(c, "load 1").find("OK") != std::string::npos);
    CHECK(c.program().background == before.background);
    CHECK(send(c, "steady 7 8").find("OK") != std::string::npos);
    CHECK(pins.red == 7 && pins.white == 8);
    CHECK(send(c, "start").find("OK") != std::string::npos && c.runner().active());
    CHECK(pins.red == 60 && pins.white == 30);
    for (const char* locked : {"bg 0 0", "load 1", "save 1", "steady 0 0", "l 1", "start"})
        CHECK(send(c, locked).find("ERR") != std::string::npos);
    clockUs = c.runner().phaseStartedUs() + 100000;
    Serial.tx.clear(); loop(c);
    CHECK(c.runner().phase() == Phase::Gap && pins.red == 5 && pins.white == 30);
    CHECK(Serial.tx.find("p=2") != std::string::npos);
    CHECK(send(c, "stop").find("OK") != std::string::npos && pins.red == 0 && pins.white == 0);
    CHECK(send(c, "start").find("OK") != std::string::npos);
    Serial.space = 0;
    clockUs = c.runner().phaseStartedUs() + 100000; loop(c);
    clockUs = c.runner().phaseStartedUs() + 200000; loop(c);
    CHECK(c.runner().active() && c.runner().pulseIndex() == 2);
    Serial.space = 16; loop(c);
    CHECK(send(c, "status").find("dropped=1") != std::string::npos);
    CHECK(send(c, "stop").find("OK") != std::string::npos);
    std::cout << "PASS serial parser, malformed/oversized commands, menu access, save/load, run locking, events, and UART backpressure\n";
}
