#include "Hardware.h"
#include <Input.h>
#include <OutputMapping.h>
#include <LiquidCrystal.h>
#include <avr/power.h>

using namespace lightpulse;
namespace {
LiquidCrystal lcd(8, 9, 4, 5, 6, 7);
Encoder leftEncoder;
Button leftButton;
#if !LP_SERIAL_DIAGNOSTICS
Encoder rightEncoder;
Button rightButton;
#endif
Levels previous{ };
bool firstOutput = true;
char desired[2][17];
char shown[2][16];
uint8_t cursor = 0;
uint32_t lastRender = 0;
uint32_t lastCharacter = 0;

// physical left is the analog-header encoder; physical right shares the uart
uint8_t leftState() { return PINC & 3; }
bool leftPressed() { return !(PINC & _BV(PC2)); }
#if !LP_SERIAL_DIAGNOSTICS
uint8_t rightState() { return ((PIND >> 2) & 1) | ((PIND & 1) << 1); }
bool rightPressed() { return !(PIND & _BV(PD1)); }
#endif

void redOutput(uint8_t level) {
    const uint8_t duty = pwmCompare(level, kRedMaxDuty);
    // detach the timer at endpoints to guarantee constant off/on logic levels
    if (level == 0 || duty == 255) {
        if ((duty == 255) == kRedActiveHigh) PORTB |= _BV(PB2); else PORTB &= ~_BV(PB2);
        TCCR1A &= ~(_BV(COM1B1) | _BV(COM1B0));
    } else {
        OCR1B = duty;
        TCCR1A = (TCCR1A & ~(_BV(COM1B1) | _BV(COM1B0))) | _BV(COM1B1) | (kRedActiveHigh ? 0 : _BV(COM1B0));
    }
}
void whiteOutput(uint8_t level) {
    const uint8_t duty = pwmCompare(level, kWhiteMaxDuty);
    // white 100% remains pwm at compare=100, matching the original installed range
    if (level == 0 || duty == 255) {
        if ((duty == 255) == kWhiteActiveHigh) PORTD |= _BV(PD3); else PORTD &= ~_BV(PD3);
        TCCR2A &= ~(_BV(COM2B1) | _BV(COM2B0));
    } else {
        OCR2B = duty;
        TCCR2A = (TCCR2A & ~(_BV(COM2B1) | _BV(COM2B0))) | _BV(COM2B1) | (kWhiteActiveHigh ? 0 : _BV(COM2B0));
    }
}
}

void beginHardware() {
    static_assert(F_CPU == 8000000UL, "the firmware clock and Arduino timebase must agree");
    // the stock bootloader runs at 16 mhz; only the application divides the clock
    clock_prescale_set(clock_div_2);
    TCCR1A = 0;
    TCCR1B = 0;
    TCCR2A = 0;
    TCCR2B = 0;
    digitalWrite(10, kRedActiveHigh ? LOW : HIGH);
    digitalWrite(3, kWhiteActiveHigh ? LOW : HIGH);
    pinMode(10, OUTPUT);
    pinMode(3, OUTPUT);
    TCNT1 = 0;
    TCNT2 = 0;
    // timer1: 8-bit phase-correct, 8 mhz / 510 = 15.686 khz on d10 only
    TCCR1A = _BV(WGM10);
    TCCR1B = _BV(CS10);
    // timer2: fast pwm, 8 mhz / 256 = 31.25 khz on d3 only
    TCCR2A = _BV(WGM21) | _BV(WGM20);
    TCCR2B = _BV(CS20);
    applyLight(Levels{});
#if !LP_SERIAL_DIAGNOSTICS
    pinMode(2, INPUT_PULLUP);
    pinMode(0, INPUT_PULLUP);
    pinMode(1, INPUT_PULLUP);
    rightEncoder.begin(rightState());
    rightButton.begin(rightPressed(), millis());
#endif
    // preserve the original external pull-up arrangement on the analog header
    pinMode(A0, INPUT);
    pinMode(A1, INPUT);
    pinMode(A2, INPUT);
    leftEncoder.begin(leftState());
    leftButton.begin(leftPressed(), millis());
    lcd.begin(16, 2);
    for (uint8_t row = 0; row < 2; ++row)
        for (uint8_t col = 0; col < 16; ++col) shown[row][col] = '\0';
    lastRender = micros() - 100000UL;
}

void applyLight(Levels levels) {
    if (firstOutput || levels.red != previous.red) redOutput(levels.red);
    if (firstOutput || levels.white != previous.white) whiteOutput(levels.white);
    previous = levels;
    firstOutput = false;
}

void pollControls(Controller& controller) {
    const uint32_t nowMs = millis();
    const int8_t left = leftEncoder.sample(leftState());
    if (left) controller.left(left * kLeftDirection);
    const bool back = leftButton.sample(leftPressed(), nowMs);
    bool enter = false;
#if !LP_SERIAL_DIAGNOSTICS
    const int8_t right = rightEncoder.sample(rightState());
    if (right) controller.rightAt(right * kRightDirection, nowMs);
    enter = rightButton.sample(rightPressed(), nowMs);
#endif
    // handle at most one press so a simultaneous stop cannot reopen another page
    if (back) controller.back();
    else if (enter) controller.enter(micros());
}

void updateDisplay(const Controller& controller, uint32_t nowUs) {
    if (uint32_t(nowUs - lastRender) >= 100000UL) {
        controller.render(desired[0], desired[1], nowUs);
        lastRender = nowUs;
    }
    if (uint32_t(nowUs - lastCharacter) < 250) return;
    // write just one changed character per pass, returning to timing between writes
    for (uint8_t checked = 0; checked < 32; ++checked) {
        const uint8_t row = cursor / 16, col = cursor % 16;
        cursor = (cursor + 1) % 32;
        if (shown[row][col] != desired[row][col]) {
            lcd.setCursor(col, row);
            lcd.write(desired[row][col]);
            shown[row][col] = desired[row][col];
            lastCharacter = micros();
            return;
        }
    }
}
