#include "Hardware.h"

#if LP_SERIAL_DIAGNOSTICS
#include <avr/pgmspace.h>
#include <stdlib.h>
#include <string.h>

using namespace lightpulse;
namespace {
char input[96];
uint8_t inputSize = 0;
bool overflowed = false;
char output[160];
uint8_t outSize = 0, outPosition = 0;
uint32_t seenTransition = 0, dropped = 0;

void ready() { outSize = strlen(output); outPosition = 0; }
void reply(bool ok) {
    if (ok) strcpy_P(output, PSTR("OK\n"));
    else strcpy_P(output, PSTR("ERR invalid, locked, or empty slot\n"));
    ready();
}

bool numbers(uint32_t* values, uint8_t count) {
    for (uint8_t i = 0; i < count; ++i) {
        const char* token = strtok(nullptr, " ");
        if (!token || !*token) return false;
        uint32_t value = 0;
        while (*token) {
            if (*token < '0' || *token > '9' || value > 3600000UL) return false;
            value = value * 10 + (*token++ - '0');
        }
        if (value > 3600000UL) return false;
        values[i] = value;
    }
    return strtok(nullptr, " ") == nullptr;
}

void command(Controller& controller) {
    char* cmd = strtok(input, " ");
    if (!cmd) { reply(false); return; }
#define IS(name) (strcmp_P(cmd, PSTR(name)) == 0)
    if (IS("status")) {
        const Levels l = controller.output();
        const Runner& r = controller.runner();
        snprintf_P(output, sizeof(output), PSTR("S t=%lu p=%u b=%u n=%u r=%u w=%u late=%lu dropped=%lu\n"),
            micros(), unsigned(r.phase()), r.blockIndex() + 1, r.pulseIndex(), l.red, l.white,
            static_cast<unsigned long>(r.maxLatenessUs()), static_cast<unsigned long>(dropped));
        ready(); return;
    }
    if (IS("screen")) {
        char a[17], b[17]; controller.render(a, b, micros());
        snprintf_P(output, sizeof(output), PSTR("LCD|%s|%s|\n"), a, b);
        ready(); return;
    }
    if (IS("help")) {
        strcpy_P(output, PSTR("help status screen l N r N ok back stop start bg R W blocks N block I R W ONms GAPms N end 0|1 steady R W save N load N\n"));
        ready(); return;
    }
    if (IS("l") || IS("r")) {
        char* argument = strtok(nullptr, " ");
        char* end = nullptr;
        const long value = argument ? strtol(argument, &end, 10) : 0;
        const bool valid = argument && *argument && end && !*end && value >= -10 && value <= 10 && !strtok(nullptr, " ") && !controller.locked();
        if (valid) { if (IS("l")) controller.left(value); else controller.right(value); }
        reply(valid); return;
    }
    uint32_t v[6];
    bool ok = false;
    if (IS("stop")) { if (numbers(v, 0)) { controller.allOff(); ok = true; } }
    else if (IS("back")) { if (numbers(v, 0)) { controller.back(); ok = true; } }
    else if (IS("ok")) { if (numbers(v, 0)) { controller.enter(micros()); ok = true; } }
    else if (IS("start")) { if (numbers(v, 0)) ok = controller.start(micros()); }
    else if (IS("steady")) {
        if (numbers(v, 2) && v[0] <= 100 && v[1] <= 100) {
            Levels l; l.red = v[0]; l.white = v[1]; ok = controller.setSteady(l);
        }
    } else if (IS("save") || IS("load")) {
        if (numbers(v, 1) && v[0] >= 1 && v[0] <= kSlots && !controller.locked()) {
            // storage is blocking; switch the actual pins off before any eeprom write
            controller.allOff(); applyLight(Levels{});
            ok = IS("save") ? controller.save(v[0] - 1) : controller.load(v[0] - 1);
        }
    } else if (!controller.locked()) {
        Program p = controller.program();
        if (IS("bg")) {
            if (numbers(v, 2) && v[0] <= 100 && v[1] <= 100) {
                p.background.red = v[0]; p.background.white = v[1]; ok = true;
            }
        } else if (IS("blocks")) {
            if (numbers(v, 1) && v[0] >= 1 && v[0] <= kMaxBlocks) { p.blockCount = v[0]; ok = true; }
        } else if (IS("end")) {
            if (numbers(v, 1) && v[0] <= 1) { p.endBackground = v[0]; ok = true; }
        } else if (IS("block")) {
            if (numbers(v, 6) && v[0] >= 1 && v[0] <= kMaxBlocks && v[1] <= 100 && v[2] <= 100 && v[5] >= 1 && v[5] <= kMaxCycles) {
                Block& b = p.blocks[v[0] - 1];
                b.pulse.red = v[1]; b.pulse.white = v[2]; b.onMs = v[3]; b.gapMs = v[4]; b.cycles = v[5];
                ok = true;
            }
        }
        if (ok) ok = controller.setProgram(p);
    }
    applyLight(controller.output());
    reply(ok);
#undef IS
}
}

void beginDiagnostics() {
    Serial.begin(38400);
    strcpy_P(output, PSTR("Light-Pulse diagnostic v1; encoder1 D0/D1 must be disconnected; help\n"));
    ready();
}

void pollDiagnostics(Controller& controller) {
    // send only what fits; serial traffic must never wait for the uart
    uint8_t allowance = Serial.availableForWrite();
    if (allowance > 16) allowance = 16;
    while (allowance-- && outPosition < outSize) Serial.write(output[outPosition++]);
    const uint32_t transition = controller.runner().transitionCount();
    if (transition != seenTransition) {
        seenTransition = transition;
        if (outPosition == outSize) {
            const Runner& r = controller.runner(); const Levels l = controller.output();
            snprintf_P(output, sizeof(output), PSTR("E t=%lu p=%u b=%u n=%u r=%u w=%u late=%lu\n"),
                micros(), unsigned(r.phase()), r.blockIndex() + 1, r.pulseIndex(), l.red, l.white, static_cast<unsigned long>(r.maxLatenessUs()));
            ready();
        } else ++dropped;
    }
    if (outPosition != outSize) return;
    // cap input work per loop, and discard an entire oversized command
    for (uint8_t i = 0; i < 16 && Serial.available(); ++i) {
        const char ch = Serial.read();
        if (ch == '\r') continue;
        if (ch == '\n') {
            input[inputSize] = '\0';
            if (overflowed) reply(false); else command(controller);
            inputSize = 0; overflowed = false;
            break;
        }
        if (inputSize < sizeof(input) - 1 && !overflowed) input[inputSize++] = ch;
        else overflowed = true;
    }
}
#else
void beginDiagnostics() {}
void pollDiagnostics(lightpulse::Controller&) {}
#endif
