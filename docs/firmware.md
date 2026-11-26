# Firmware behavior and implementation

## Protocol model

A program contains a shared background (red and white), one to four blocks, and an end-light choice. Each block contains absolute pulse red/white settings, on-time, gap, and repeat count. All blocks run once in order; repeats belong to each block. Changing background between blocks, ramps, external triggers, Wi-Fi, named presets, and scientific run-log storage are not implemented in v1.

Start immediately applies block 1's pulse levels. Each pulse ends in background if another pulse remains. The outgoing block supplies the gap before the next block. After the last pulse, the selected end state takes effect immediately: background (default) or off. Either button during a run or at the completion screen commands off and returns home. A timing fault also commands off and stays visible until acknowledged.

For a block followed by another block, duration is `count × (on + gap)`. For the last block it is `count × on + (count − 1) × gap`. Example: three 100 ms pulses with 200 ms gaps, followed by two 500 ms pulses with 1 s gaps, take 2.9 s including the inter-block gap. The total has no initial delay or final hold duration.

Red/white percentages are independent PWM commands; their sum need not be 100%. They are not calibrated photon flux, and a numerically fixed mixture is not necessarily a fixed optical mixture.

## Timing

`Runner` uses unsigned microsecond differences, so phase timing works across the roughly 71.6-minute `micros()` wrap. The maximum single phase is 60 minutes. Totals use 64 bits; four blocks of 9,999 cycles are supported without arithmetic overflow. The running program is a snapshot, and the controller rejects edits and storage operations during a run.

Transitions stay anchored to scheduled boundaries instead of accumulating loop delays. If a transition is more than 5 ms late, execution stops with **Timing fault OFF** rather than silently skipping phases. This threshold detects a software stall after it occurs; it cannot undo an extended exposure. The main loop repeatedly services timing between controls, serial, and display work. LCD output is limited to one changed character per pass; the full display is rendered at 10 Hz. Serial writes only use available buffer space; if a previous message is pending, a new event may be dropped and counted.

The target use includes 100 ms pulses. The 10 ms lower setting limit is an available command resolution, not a measured optical timing specification. GPIO changes, timer-buffer latching, driver response, and light output must be measured at the bench. The Uno's oscillator tolerance also affects real timing. Software reports cannot establish physical timing accuracy.

## PWM and pins

| Function | Pins / configuration |
| --- | --- |
| Red PWM | D10 / OC1B; Timer1 8-bit phase-correct, no timer prescaling |
| White PWM | D3 / OC2B; Timer2 fast PWM, no timer prescaling |
| LCD | RS D8, enable D9, data D4–D7 |
| Left encoder | Rotation D2/D0; press D1; internal pull-ups |
| Right encoder | Rotation A0/A1; press A2; original external pull-up arrangement |
| USB serial | D0/D1, diagnostic build only, 38,400 baud |

The physical Uno has its normal 16 MHz oscillator. At the start of application setup, its CPU clock is divided by two. PlatformIO builds the entire Arduino application with `F_CPU=8000000`, so core timekeeping, LCD delays, and serial calculations agree with the application clock. No fuse or bootloader change is made. The stock bootloader still receives uploads at 115,200 baud before the application changes its clock. PlatformIO documents the [Uno target and clock override](https://docs.platformio.org/page/boards/atmelavr/uno.html); the [Arduino AVR timebase implementation](https://github.com/arduino/ArduinoCore-avr/blob/master/cores/arduino/wiring.c) uses the configured build clock.

This predicts about 15.686 kHz on D10 and 31.25 kHz on D3, matching the **actual timer modes implied by the supplied source**. These are not measured values from the installed firmware. The original misplaced Timer1 waveform bit is not copied. Duplicate PWM outputs on D9/D11 are disabled; D9 remains exclusively LCD enable. No `analogWrite()` or `tone()` is used.

At 0% and 100%, the channel is disconnected from its timer and driven to a static logic level, avoiding residual PWM spikes at zero. Startup commands both channels off before LCD initialization. Reset/bootloader intervals precede application control, so absence of a reset-time optical flash still needs verification. Red/white assignment, active-high polarity, and encoder direction are explicit assumptions in `Hardware.h`. The shield's D10 backlight connection and A0 keypad overlap remain physical checks. The driver topology and allowed command range are not established by the source alone.

## Storage

EEPROM bytes 0–511 hold four slots, two 64-byte banks per slot. Each record contains a magic identifier, schema version, payload size, generation number, explicitly encoded little-endian fields, CRC-16, and a final commit byte. The newer valid bank wins. Save invalidates the target commit byte, writes a full new record, then commits last; the older valid bank remains available throughout. Load validates ranges as well as the checksum. Empty, corrupted, or unsupported records do not replace the current program.

Saves happen only on explicit confirmation, while no program is running. Knob changes cause no EEPROM writes. Startup loads no slot automatically and emits no light. Steady-mode settings are volatile. The original EEPROM is part of the pre-upload backup because saving new programs will reuse its address space.

## Validation recorded on 26 November 2026

- macOS arm64; PlatformIO Core 6.2.0; Atmel AVR 5.1.0; AVR GCC 7.3.0; Arduino AVR package 5.2.0; LiquidCrystal 1.0.7.
- `pio run -e uno -e uno_serial` succeeded for both environments.
- Normal build: 14,796 bytes flash, 412 bytes static RAM. Diagnostic build: 18,490 bytes flash, 853 bytes static RAM. Stack use is additional.
- 16 native test groups passed with AddressSanitizer and UndefinedBehaviorSanitizer: phase transitions, absolute background/pulse levels, completion, stop, multi-block gaps, minimum/maximum durations, maximum repeats, timer wrap, delayed scheduling, validation, EEPROM round trips/corruption/interrupted writes, menu operation, and encoder/button handling.
- The actual diagnostic parser was also host-tested for invalid/oversized input, save/load, live commands, run locking, event reporting, and UART backpressure.
- Four Python tool tests passed: explicit upload-port selection, matching backup manifests, mismatched readback rejection, and failed-read rejection. These tests use mocked I/O and do not access a board.
- All original handoff checksums still match.

No firmware has been uploaded, no original-board backup has been taken, and no physical signal, LCD, encoder, or optical acceptance check has been completed yet.
