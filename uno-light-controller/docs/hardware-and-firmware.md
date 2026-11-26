# Instrument and source notes

## What was established at the bench

- The user operated the lamp and observed that red and white intensity can be changed independently. One spoken message starts “The white doesn't work” and immediately corrects itself. The later description explicitly confirms independent red and white control.
- Arduino Uno R3 with USB-B, barrel jack and socketed processor. The display shield is marked ITEAD STUDIO LCD1602 Key Shield 1.1. There are two panel-mounted knobs. White wires visibly terminate at their terminals. The two yellow wires run from the digital-header area toward a custom board near a folded copper strip.
- Pin count reported by the user, viewing the underside with writing upright, Arduino logo at left and USB on the right: fourth contact from the left on the top digital header, then eleventh contact overall (third in the second group). The first group is D0–D7. The reported positions correspond to D3 and D10. This identifies header positions. Continuity, waveform, polarity, channel assignment on the installed unit and PWM frequencies remain to be measured.
- External Mean Well HLG-80H-42A is labeled 42 V DC, 1.95 A. Those are supply ratings. The Uno uses nominal 5 V logic. The 42 V rating is not an Arduino pin voltage. Red and black wires are attached near the Uno power-jack pads; the photos do not establish the voltage actually supplied there.
- Long green PCB marked LW-PS 1.2 Rev_B, with PWM, GND_2, LED markings, U3 and inductor L3. Another assembly has a folded copper sheet near a tabbed black power component, an IC3 marking, and wiring to small white boards. A heat spreader and MOSFET are plausible. No readable part number or complete schematic establishes the switching topology, input thresholds, isolation or current limits. Wire insulation colors are clues only.
- The lamp head is separate, finned and mounted on a stand above the sample position. The available pictures show the head, enclosure, external supply, boards, encoder wiring and detached Uno.

## Pin map in the supplied file

| Uno pin(s) | Use in sketch | Notes for this instrument |
| --- | --- | --- |
| D3 / D11 | OC2B / OC2A, written from coldPerPWM (white) | D3 matches one yellow wire by the reported count. D11 is the duplicate timer output in this file. |
| D10 / D9 | OC1B / OC1A, written from warmPerPWM (red) | D10 matches the other yellow wire. D9 also drives LCD enable. Stock shield documentation assigns D10 to backlight. Verify any physical modification and interaction with the display. |
| D8, D9, D4–D7 | LiquidCrystal RS, enable, data bits 4–7 | Parallel 16×2 display. The pin assignment is explicit in the constructor. |
| D2, D0; D1 | Encoder 1 rotation A/B; active-low press | Decoded from PIND, with internal pull-ups enabled. D0/D1 also serve USB serial RX/TX. Account for encoder loading when connecting serial or uploading. |
| A0, A1; A2 | Encoder 2 rotation A/B; active-low press | Decoded from PINC. Configured as INPUT. Stock shield keypad resistor ladder also uses A0. Some resistors are visible, but their connections are unverified. |

Decode using State() and the ENC macros. Several BUTTON*_INPUT definitions and comments disagree with the code actually executed. The keypad-reading helper exists but is never called. Avoid assuming shield buttons are available for the menu without testing. The LCD library may change timer-pin behavior when it writes the display. Driving both duplicate pins is unnecessary until a physical connection requires it.

## How the original sketch runs

1. setup() halves the processor clock using CLKPR. It sets up encoder inputs and timers, writes 255 to the four PWM compare registers, initializes the LCD, and prints RED and WHITE.
2. loop() calls enc_test() then lcdPrintWhiteRed(). Two state readers decode quadrature transitions (four per detent), sampling twice with a nominal 100 µs debounce delay. The push switch toggles F/C independently. Fine step is 1 percentage point, coarse step 10. Values clamp to 0–100. The code's CW branch decrements and CCW increments; physical orientation depends on the wiring.
3. warmPer starts at 127 and clamps to 100 on the first pass. Red duty uses integer arithmetic warmPer * 255 / 100. The second encoder adjusts masterVal, which starts at 100. LCD refresh and PWM register writes occur on a value or mode change.
4. White is the discrepancy. The display prints masterVal. OCR2A and OCR2B receive coldPerPWM, initialized to 127 and never recomputed. This source commands white fully on at startup and about 50% after the first update, even if the displayed WHITE percentage changes. Startup duration and actual optical behavior were never measured.
5. The real unit dims white. A different installed revision is a plausible explanation. Matching D3 and D10 pin positions does not prove source identity. Earlier suggestions that white is broken on the lamp or that 50% is a documented safety limit have no bench support.

## Timer details a port can easily miss

For a standard 16 MHz Uno build, the divide-by-two clock prescaler makes the CPU run at 8 MHz. Arduino core timekeeping still assumes its build clock. A nominal 1000 ms wait based on millis() could take about two real seconds. The old debouncing delay is affected too. Establish real-time behavior with the timer configuration chosen for the new firmware. Do not silently replace the original PWM with stock analogWrite() defaults.

Timer2 uses fast PWM with no timer prescaler. With 8 MHz and a 256-count period, the expected carrier is 31.25 kHz on D3/D11. Timer1's code puts _BV(WGM12) in TCCR1A even though WGM12 belongs in TCCR1B. TCCR1B is then assigned only CS10. On the ATmega328P this leaves the waveform mode bits at 0001 (8-bit phase-correct PWM); 8 MHz / 510 is about 15.69 kHz on the timer output, assuming the pin remains connected to the timer. Treat these as predictions for the supplied source, not scope readings from the unit. Do not “fix” the register placement without deciding what carrier to reproduce. Confirm the carrier, duty at both endpoints, and a true dark state on each channel.

## References

- [Arduino Uno Rev3 specifications](https://store.arduino.cc/products/arduino-uno-rev3/)
- [ITEAD Arduino 1602 LCD Shield datasheet, mirror](https://www.electrokit.com/upload/product/41010/41010285/DS_IM120417018_Arduino1602LCDShield.pdf) (published family pinout; verify the installed v1.1 board)
- [Microchip ATmega328P product and datasheet](https://www.microchip.com/en-us/product/atmega328p)
- [Espressif hardware FAQ](https://docs.espressif.com/projects/esp-faq/en/latest/hardware-related/hardware-design.html)
