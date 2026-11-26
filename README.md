# Light-Pulse_Shilo

Arduino Uno firmware for Shilo's red/white photosynthesis lamp. Keep steady manual illumination, or run repeatable pulse programs using the existing two push encoders and 16×2 display.

**Status:** the revised live-dimming interface was flashed and verified on the actual Uno on 26 November 2026. The operator confirmed the display, controls, and lamp on/off operation with the previous interface; the revised feel still needs an operator check. Pulse/timing measurements are pending. The original handoff remains unchanged in [`uno-light-controller/`](uno-light-controller/README.md), and the original binary is backed up locally. See the [device record](docs/device-2026-11-26.md).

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
| Press either during a run | Stop and command both channels off |

The home menu contains **Steady light**, **Pulse program**, **Load program**, **Save program**, **All lights off**, and **Controls**. Startup is always off; loading a saved program does not start it.

For steady light, open **Steady light** and turn the knobs: **left changes red, right changes white**, one percentage point per detent. Both values appear together and take effect immediately. There is no separate Turn ON menu. Right press confirms the mixture and returns home with the light still running; the home screen shows **ON**. Left press from steady mode or home turns it off. Reopening steady mode resumes its current-session settings; a power cycle resets them to zero. Opening a pulse program or storage menu turns steady light off.

For pulses, select a parameter and press **OK** to edit it. Turn the right knob to change the value and the left knob to choose its adjustment step. **OK accepts** and returns to the same menu item; **Back cancels** and restores the previous value. Editing background or pulse intensity previews the corresponding red/white mixture and shows **LIVE**; leaving that editor ends the preview. Browsing a parameter, changing times/counts, and reviewing a program do not emit light. Use **Review & run** to review total pulse count and duration (turn left between the two), then press right to start.

In parameter editors, the left knob selects **10 ms, 100 ms, 1 s, 10 s, or 1 minute** for time, **1%/10%** for levels, or **1/10/100** for count. The current step appears beside `L:` and the value beside `R:`. Presses never change the step size. `*` marks an unsaved program; OK accepts an edit in memory, while **Save program** explicitly stores it in EEPROM. **Controls** explains the gestures on the instrument.

Example LCD pages:

```text
L:Red  10% Back
R:Wht   5% OK

Bg white L:+1%
R:30% LIVE

B1 on L:+100ms
R:1.00s

B1/2 P2/3
PULSE R:Stop
```

Pulse levels are **absolute**, not added to the background. For red pulses with constant white background, use the same white setting in background and pulse levels. The gap starts when a pulse ends. Between blocks, the outgoing block's gap applies. There is no gap after the final pulse of the final block. A zero gap joins consecutive pulses without an intervening background phase. [Firmware details](docs/firmware.md).

The installed original binary revealed that white used PWM compare values 0–100, while red used 0–255. This firmware preserves those ranges: displayed white 100% still corresponds to roughly 39% PWM duty. These settings are not calibrated photon flux.

## Build and test

From this repository's root on this Mac:

```sh
~/.platformio/penv/bin/pio run -e uno -e uno_serial
python3 tools/test_native.py
python3 -m unittest discover -s tests -p 'test_tools.py'
```

The project pins Atmel AVR 5.1.0 and LiquidCrystal 1.0.7. PlatformIO installs the compiler and Arduino core. `uno` is the normal firmware; `uno_serial` is the diagnostic variant. The application runs at 8 MHz to reproduce the supplied source's timer carriers, with the Arduino timebase compiled for that same clock. The board, bootloader, and upload baud rate remain those of a standard Uno.

Firmware entry point: [`firmware/light_pulse/light_pulse.ino`](firmware/light_pulse/light_pulse.ino). The shared, host-tested timing/menu/storage code is in [`lib/LightPulse/src/`](lib/LightPulse/src/).

## When the device arrives

Follow the [bench bring-up instructions](docs/bench.md): identify the actual Uno, preserve the original firmware or use a spare, verify the wiring assumptions, then upload to an explicitly specified port. The physical right encoder uses D0/D1, so the normal build disables serial. **The serial build requires disconnecting that encoder's D0/D1 connections.** A serial console cannot diagnose the full original two-knob interface simultaneously on that wiring.

The original Uno application has a verified binary backup. Its bootloader returns flash data for EEPROM reads, so the EEPROM readback is explicitly marked invalid. The flash upload did not write EEPROM. The unrelated ESP32 seen during initial development was not opened or changed.
