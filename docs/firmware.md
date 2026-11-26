# Firmware behavior and implementation

## Protocol model

A program contains a shared background (red and white), one to four blocks, and an end-light choice. Each block contains absolute pulse red/white settings, on-time, gap, and repeat count. All blocks run once in order; repeats belong to each block. Changing background between blocks, ramps, external triggers, Wi-Fi, named presets, and scientific run-log storage are not implemented in v1.

Start immediately applies block 1's pulse levels. Each pulse ends in background if another pulse remains. The outgoing block supplies the gap before the next block. After the last pulse, the selected end state takes effect immediately: background (default) or off. Either button during a run or at the completion screen commands off and returns home. A timing fault also commands off and stays visible until acknowledged.

For a block followed by another block, duration is `count × (on + gap)`. For the last block it is `count × on + (count − 1) × gap`. Example: three 100 ms pulses with 200 ms gaps, followed by two 500 ms pulses with 1 s gaps, take 2.9 s including the inter-block gap. The total has no initial delay or final hold duration.

Red/white percentages are independent settings within the original controller's channel ranges; their sum need not be 100%. Red maps 0–100% to compare values 0–255, white to 0–100. The white mapping was recovered from the installed original binary before uploading. They are not calibrated photon flux, and a numerically fixed mixture is not necessarily a fixed optical mixture.

## Interaction and light previews

The physical right press is always OK (open/accept/confirm); the physical left press is always Back (return/cancel). Both physical knobs increase clockwise; the left electrical direction is inverted based on the operator's observation. During a run, either press stops and turns off before returning home. The remaining time stays visible continuously in pulse and gap phases; no Stop hint alternates over it. Numeric presses never change scales. Repeated button hints have been removed from normal pages and remain available in Controls.

Steady mode is a direct two-channel dimmer: left rotation controls red and right rotation controls white, with both values visible and immediately applied. Entering steady mode enables its remembered current-session mixture. Right OK returns home and holds that illumination; Home visibly says ON when either channel is nonzero. Back from steady or Home turns it off. Opening program editing or save/load disables steady illumination; opening Controls preserves it until Back. Power-up still starts at zero and off.

Program and block menus are browse-only. OK opens a draft parameter editor; left rotation selects step size and right rotation changes the draft value. OK commits the value and returns to the same item, except that confirming pulse count highlights the following Start program action. Back discards the draft and returns to that item. Intensity editors output a LIVE preview of the complete background or block pulse mixture, including the other channel. Accepting or canceling ends the preview. Other parameter editors and program review output zero. EEPROM is written only by explicit Save, and the running program remains immutable.

Start program appears first in the program menu and last in every block menu. It opens a review screen with an explicit Start now action; only another right press starts the entire program from block 1. Back from review restores the originating menu and selection. Simultaneous presses retain Back priority and cannot start a run.

Gap editors default to 1-second steps, or 1-minute steps for values already at least a minute. On-time defaults to 10 ms below a second, 1 s below a minute, or 1 minute. All five time steps remain selectable with the left knob. Changing scale alone does not change the draft; turning right moves to the next/previous multiple of the effective step. For example, a two-second gap becomes exactly one minute on the first upward minute step; five slow detents reach five minutes. This also allows precise correction after a coarse adjustment.

Only time and pulse-count editors accelerate physical right rotation. The first two detents use the base step. Sustained same-direction detents no more than 140 ms apart use 10×; after five such intervals, an interval no more than 60 ms uses 100×. A pause above 140 ms, direction reversal, left rotation, or editor/screen change resets acceleration. Time/count bounds still clamp normally. Menus and level controls remain unaccelerated; serial `r` commands use the base step. The portable tests exercise acceleration through the same timestamped controller entry point as the hardware.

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
| Physical left encoder | Rotation A0/A1; press A2; original external pull-up arrangement |
| Physical right encoder | Rotation D2/D0; press D1; internal pull-ups |
| USB serial | D0/D1, diagnostic build only, 38,400 baud |

The physical Uno has its normal 16 MHz oscillator. At the start of application setup, its CPU clock is divided by two. PlatformIO builds the entire Arduino application with `F_CPU=8000000`, so core timekeeping, LCD delays, and serial calculations agree with the application clock. No fuse or bootloader change is made. The stock bootloader still receives uploads at 115,200 baud before the application changes its clock. PlatformIO documents the [Uno target and clock override](https://docs.platformio.org/page/boards/atmelavr/uno.html); the [Arduino AVR timebase implementation](https://github.com/arduino/ArduinoCore-avr/blob/master/cores/arduino/wiring.c) uses the configured build clock.

This predicts about 15.686 kHz on D10 and 31.25 kHz on D3. Inspection of the installed original binary confirmed its divide-by-two clock and the same timer configurations implied by the supplied source. These are not oscilloscope measurements. The original misplaced Timer1 waveform bit is not copied. Duplicate PWM outputs on D9/D11 are disabled; D9 remains exclusively LCD enable. No `analogWrite()` or `tone()` is used.

At 0%, each channel is disconnected from its timer and driven to a static off level, avoiding residual PWM spikes at zero. Red 100% is static on. White 100% stays in PWM mode at compare=100, preserving the installed original controller's upper command. Startup commands both channels off before LCD initialization. Reset/bootloader intervals precede application control, so absence of a reset-time optical flash still needs verification. Red/white assignment, active-high polarity, and encoder direction are explicit assumptions in `Hardware.h`; channel ranges are in `OutputMapping.h`. The shield's D10 backlight connection and A0 keypad overlap remain physical checks. The driver topology and optical response are not established by binary inspection alone.

## Storage

EEPROM bytes 0–511 hold four slots, two 64-byte banks per slot. Each record contains a magic identifier, schema version, payload size, generation number, explicitly encoded little-endian fields, CRC-16, and a final commit byte. The newer valid bank wins. Save invalidates the target commit byte, writes a full new record, then commits last; the older valid bank remains available throughout. Load validates ranges as well as the checksum. Empty, corrupted, or unsupported records do not replace the current program.

Saves happen only on explicit confirmation, while no program is running. Knob changes cause no EEPROM writes. Startup loads no slot automatically and emits no light. Steady-mode settings are volatile. The connected Uno's bootloader aliases EEPROM reads to flash; its EEPROM backup is invalid. The upload leaves EEPROM untouched, while saving new programs later reuses its address space. The backup tool now rejects this alias instead of treating repeated matching reads as a valid EEPROM backup.

## Validation recorded on 26 November 2026

- macOS arm64; PlatformIO Core 6.2.0; Atmel AVR 5.1.0; AVR GCC 7.3.0; Arduino AVR package 5.2.0; LiquidCrystal 1.0.7.
- `pio run -e uno -e uno_serial` succeeded for both environments.
- The continuous-countdown revision compiled for both Uno environments. Memory sizes and the uploaded application hash are recorded in the device record. Stack use is additional to the reported static RAM.
- 23 native test groups passed with AddressSanitizer and UndefinedBehaviorSanitizer: phase transitions, absolute background/pulse levels, completion, stop, multi-block gaps, minimum/maximum durations, maximum repeats, timer wrap, delayed scheduling, validation, EEPROM round trips/corruption/interrupted writes, menu operation, encoder/button handling, recovered output ranges, live preview acceptance/cancellation, separate scale selection, steady confirm/back/restart behavior, exact five-minute entry, explicit start from a block, acceleration precision/reversal/pause/wrap, context resets, and accelerated bounds.
- The actual diagnostic parser was also host-tested for invalid/oversized input, save/load, live commands, run locking, event reporting, and UART backpressure.
- The manual's 44 LCD captures come from the real portable controller. Its worked example also checks uninterrupted countdown rendering across both intervals of the former alternating display and saving/loading through an in-memory controller restart. These checks do not read or write the actual Uno's EEPROM.
- Five Python tool tests passed: explicit upload-port selection, matching backup manifests, mismatched readback rejection, failed-read rejection, and detection of EEPROM reads that alias flash. These tests use mocked I/O and do not access a board.
- All original handoff checksums still match.

The current normal firmware was uploaded and verified by avrdude against on-chip flash. The first upload also received a separate full-flash readback, confirming application bytes and the unchanged bootloader. Original flash is backed up twice. The LCD and encoders remained attached, so the serial diagnostic build was not uploaded. Physical signal, LCD, encoder, and optical acceptance results are recorded separately in the [device record](device-2026-11-26.md).
