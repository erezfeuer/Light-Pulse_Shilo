# Light-Pulse_Shilo

Arduino Uno firmware for Shilo's red/white photosynthesis lamp. Keep steady manual illumination, or run repeatable pulse programs using the existing two push encoders and 16×2 display.

**Status:** the normal two-knob firmware was flashed to the actual Uno on 26 November 2026. The operator confirmed a readable display and responding controls, and the physical left/right assignment was corrected and reflashed with verification. The first upload also passed a separate full-flash readback; its bootloader was unchanged. Lamp/timing checks are still pending. The original handoff remains unchanged in [`uno-light-controller/`](uno-light-controller/README.md). See the [device record](docs/device-2026-11-26.md).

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
| Turn left | Choose a menu item or parameter |
| Turn right | Change the selected value |
| Press right | Open/confirm an action; on a number, change adjustment step |
| Press left | Back; leaving steady mode turns its outputs off |
| Press either during a run | Stop and command both channels off |

The home menu contains **Steady light**, **Pulse program**, **Load program**, **Save program**, **All lights off**, and **Knob help**. Startup is always off; loading a saved program does not start it.

For steady light, set Red and White, then choose **Turn ON**. For pulses, set the background, number of blocks, and end behavior; open **Edit block 1** to set its pulse levels, on-time, gap, and count. Use **Review & run** to review the total pulse count and duration (turn left between the two), then press right to start.

Time adjustment steps cycle through **10 ms, 100 ms, 1 s, 10 s, 1 minute**. The current step and units appear on the screen. Level steps are 1%/10%; count steps are 1/10/100. `*` marks an unsaved program. **Knob help** explains the controls on the instrument.

Example LCD pages:

```text
OFF L:pick R:OK
>Pulse program*

Background white
30% +1% R:step

B1 On +10ms
100ms R:step

B1/2 P2/3
PULSE press=STOP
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
