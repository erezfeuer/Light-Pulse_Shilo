# Light-Pulse_Shilo

Arduino Uno firmware for Shilo's red/white photosynthesis lamp. Keep steady manual illumination, or run repeatable pulse programs using the existing two push encoders and 16×2 display.

**Status:** the operator confirmed that the revised interface works well. The final display adjustment keeps the pulse/gap countdown continuously visible and was flashed and verified on the actual Uno on 26 November 2026. Electrical/optical timing measurements remain pending. The original handoff remains unchanged in [`uno-light-controller/`](uno-light-controller/README.md), and the original binary is backed up locally. See the [device record](docs/device-2026-11-26.md) for upload verification.

## User manual and printable label

- [Illustrated user manual (8-page A4 PDF)](docs/print/Light-Pulse-user-manual.pdf): actual firmware screen text, every control, worked pulse examples, saving/loading, multiple blocks, and reference.
- [Side-label A4 print sheet](docs/print/Light-Pulse-side-label-A4.pdf): print at **100% / Actual size**, check the 50 mm scale line, then cut at the marks. The label is **106 × 46 mm**, fitting inside the available 110 × 50 mm area.
- [Label at its exact page size](docs/print/Light-Pulse-side-label-106x46mm.pdf): useful for custom-size printing.

Programs persist in four EEPROM slots **only after Save program → choose slot → confirm**. OK accepts an edit in memory; it does not automatically save. Wait for **Program saved** before switching power off. After startup, Load program retrieves a saved slot; it does not run automatically. Steady-light settings are not stored.

## What is implemented

- Independent red/white settings for steady light, program background, and each pulse block (0–100% of each channel's original control range).
- Up to four blocks in a program; each block specifies pulse levels, on-time, gap, and count.
- On-time: 10 ms to 60 minutes. Gap: zero, or 10 ms to 60 minutes. Count: 1–9,999 pulses per block.
- Four numbered save slots in EEPROM, explicit save/load confirmations, checksums, and two copies per slot to tolerate interrupted saves.
- Explicit Start; either knob press stops a running program. Editing is locked during execution.
- On completion, return to background illumination or turn off, as selected in the program. Stop always commands both channels off.
- A separate serial diagnostic build and a script for checking reported transitions at the bench.

## Using the knobs

| Action | Result |
| --- | --- |
| Press right | Always OK: open the selected item, accept an edit, or confirm an action |
| Press left | Always Back: leave a menu or cancel an unconfirmed parameter edit |
| Turn knobs in steady mode | Left = red, right = white; both update the light immediately |
| Turn knobs in menus | Left selects an item; press right to open it |
| Turn knobs in a parameter editor | Left selects the displayed step; right changes the value |
| Spin right quickly when editing time or pulse count | Larger jumps; slow down or reverse for precision |
| Press either during a run | Stop and command both channels off |

The home menu contains **Steady light**, **Pulse program**, **Load program**, **Save program**, **All lights off**, and **Controls**. Both knobs increase clockwise. Startup is always off; loading a saved program does not start it. Button reminders are collected in Controls rather than repeated on every screen.

For steady light, open **Steady light** and turn the knobs: **left changes red, right changes white**, one percentage point per detent. Both values appear together and take effect immediately. There is no separate Turn ON menu. Right press confirms the mixture and returns home with the light still running; the home screen shows **ON**. Left press from steady mode or home turns it off. Reopening steady mode resumes its current-session settings; a power cycle resets them to zero. Opening a pulse program or storage menu turns steady light off.

For pulses, select a parameter and press **OK** to edit it. Turn the right knob to change the value and the left knob to choose its adjustment step. **OK accepts**; **Back cancels** and restores the previous value. Editing background or pulse intensity previews the corresponding red/white mixture and shows **LIVE**; leaving that editor ends the preview. Browsing a parameter, changing times/counts, and reviewing a program do not emit light.

**To start:** select **Start program**, either at the top of Pulse program or at the bottom of any block. Confirming the pulse count automatically highlights that action. Press right to review, then press right on **Start now** to run the entire program from block 1. Turn left during review to see pulse count or duration. Back returns to the menu you came from. There is no two-button start shortcut.

In parameter editors, the left knob selects **10 ms, 100 ms, 1 s, 10 s, or 1 minute** for time, **1%/10%** for levels, or **1/10/100** for count. The top row labels the base **step** and the bottom row shows the value. Gaps open with a seconds step, or minutes if already at least a minute. Pulse times open at 10 ms, 1 s, or 1 minute according to their current value. A fast right turn accelerates time/count changes by 10 or 100; slow turns, reversals, and entering an editor restore precise adjustment. Menus and live light levels do not accelerate.

**For a five-minute gap:** open Gap, turn left until **Gap step 1m**, then turn right slowly to **5m00.00s** and press right. From the default two-second gap this takes two left clicks and five right clicks. Time adjustments land on the selected step's grid, so the first minute click gives exactly one minute. Selecting a step alone leaves the value unchanged. Select seconds or milliseconds for fine adjustments.

Presses never change the step size. `*` marks an unsaved program; OK accepts an edit in memory, while **Save program** explicitly stores it in EEPROM. **Controls** explains the gestures on the instrument.

Example LCD pages:

```text
Red    10% LIVE
White   5% LIVE

Bg wht step 1%
30% LIVE

Gap step 1m
5m00.00s

Block 1 of 1
>Start program

B1/2 P2/3
PULSE 100ms
```

During a run, the second row continuously shows the remaining pulse or gap time. It no longer alternates to a Stop prompt; pressing either knob still stops and turns off.

Pulse levels are **absolute**, not added to the background. For red pulses with constant white background, use the same white setting in background and pulse levels. The gap starts when a pulse ends. Between blocks, the outgoing block's gap applies. There is no gap after the final pulse of the final block. A zero gap joins consecutive pulses without an intervening background phase. [Firmware details](docs/firmware.md).

The installed original binary revealed that white used PWM compare values 0–100, while red used 0–255. This firmware preserves those ranges: displayed white 100% still corresponds to roughly 39% PWM duty. These settings are not calibrated photon flux.

## Build and test

From this repository's root, using this Mac's PlatformIO installation (use `pio` instead of the full path if it is already on your PATH):

```sh
~/.platformio/penv/bin/pio run -e uno -e uno_serial
python3 tools/test_native.py
python3 -m unittest discover -s tests -p 'test_tools.py'
```

The project pins Atmel AVR 5.1.0 and LiquidCrystal 1.0.7. PlatformIO installs the compiler and Arduino core. `uno` is the normal firmware; `uno_serial` is the diagnostic variant. The application runs at 8 MHz to reproduce the supplied source's timer carriers, with the Arduino timebase compiled for that same clock. The board, bootloader, and upload baud rate remain those of a standard Uno.

Firmware entry point: [`firmware/light_pulse/light_pulse.ino`](firmware/light_pulse/light_pulse.ino). The shared, host-tested timing/menu/storage code is in [`lib/LightPulse/src/`](lib/LightPulse/src/).

To regenerate the PDFs and their 44 screen captures without connecting a device:

```sh
python3 -m venv build/docs-venv
build/docs-venv/bin/python -m pip install -r tools/requirements-docs.txt
build/docs-venv/bin/python tools/build_user_docs.py
```

This compiles `tools/manual_screens.cpp` against the real controller, exercises the documented examples using an in-memory EEPROM, and renders vector PDFs with ReportLab. LCD text is also recorded in `docs/print/lcd-screens.json`. A C++ compiler is required; the generated PDFs are included for users who only need to read or print them.

## Uploading and bench checks

Follow the [bench bring-up instructions](docs/bench.md): identify the actual Uno, preserve the original firmware or use a spare, verify the wiring assumptions, then upload to an explicitly specified port. The physical right encoder uses D0/D1, so the normal build disables serial. **The serial build requires disconnecting that encoder's D0/D1 connections.** A serial console cannot diagnose the full original two-knob interface simultaneously on that wiring.

The original Uno application has a verified binary backup. Its bootloader returns flash data for EEPROM reads, so the EEPROM readback is explicitly marked invalid. The flash upload did not write EEPROM.

Build output, local firmware backups, virtual environments under `build/`, and preview images stay outside version control. The printable PDFs are included intentionally so users can read and print them without installing build tools.
