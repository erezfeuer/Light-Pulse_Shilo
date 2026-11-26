# Bringing up the actual instrument

## Preserve and identify

Use a spare Uno if available. Otherwise preserve the original before replacing its application: the supplied sketch's white-channel behavior differs from the observed working lamp. Identify the board/USB port together with the operator. The ESP32 detected during development is unrelated.

```sh
~/.platformio/penv/bin/pio device list
python3 tools/backup_uno.py --port /dev/cu.YOUR_UNO
```

The backup script uses read-only avrdude commands (`-n`, flash/EEPROM reads), checks the ATmega328P signature, reads twice, compares full-size images, and records SHA-256 values and logs in an ignored `backups/` folder. It never erases or writes the MCU. Opening the bootloader connection resets the controller, so do this outside an experiment. Two matching reads establish readback consistency, not a tested restoration. The tool also rejects EEPROM data identical to the flash prefix; this connected Uno's bootloader exhibits that alias. Its flash backup is valid, EEPROM backup is invalid, and the performed flash-only upload left EEPROM untouched. An ISP readback or a suitable application-side reader is needed to back up EEPROM accurately. If flash cannot be backed up, retain the original board and use a spare. The original sketch and photos are preserved separately.

## Confirm the wiring assumptions

The new build assumes D10 is red, D3 is white, and each driver's command is active-high. Confirm the channels, low/high behavior, frequency, and useful range against the original instrument. Check the shield's D10 backlight and A0 keypad connections. The analog encoder pins retain the original external biasing; floating inputs require investigation rather than masking with arbitrary settings.

The physical right encoder uses D0 and D1, shared with the Uno's USB UART. During upload its contacts may load the serial lines. For diagnostics, disconnect its D0/D1 connections: the diagnostic firmware drives D1 as serial TX, which must not be shorted by the encoder's push switch. Its D2 lead can remain; the right encoder is ignored in that build. The physical left knob remains active (menu selection, editor scale, or steady red; press Back). Serial `l`, `r`, `ok`, and `back` commands exercise the same revised interactions. To check both physical knobs together, restore the normal build and original wiring. These physical positions were confirmed by the operator after the first upload.

## Upload the chosen build

After identifying the board and preserving the working reference:

```sh
~/.platformio/penv/bin/pio run -e uno -t upload --upload-port /dev/cu.YOUR_UNO
```

For the serial test, after the D0/D1 encoder connections are disconnected:

```sh
~/.platformio/penv/bin/pio run -e uno_serial -t upload --upload-port /dev/cu.YOUR_UNO
~/.platformio/penv/bin/pio device monitor --port /dev/cu.YOUR_UNO --baud 38400
```

An upload guard requires an explicit port. It does not identify the physical board for you. PlatformIO/avrdude verifies the written flash normally; do not bypass the signature or verification checks. Both variants use the same saved-program format. Do not change fuses or install a different bootloader for this project.

## Serial commands

Commands are ASCII lines ending in newline, at 38,400 baud. Values are integer percentages, milliseconds, or counts as applicable. Programs and slots use 1-based numbering. `OK` acknowledges a change; `ERR` reports invalid/locked input or a failed load/save.

| Command | Meaning |
| --- | --- |
| `help` / `status` / `screen` | Command list, state report, or current two LCD rows |
| `bg 0 30` | Background red 0%, white 30% |
| `blocks 2` | Use two blocks |
| `block 1 60 30 100 2000 20` | Block 1: red 60%, white 30%, 100 ms on, 2 s gap, 20 pulses |
| `end 1` / `end 0` | Finish with background / finish off |
| `start` / `stop` | Start current program / stop and command off |
| `steady 10 20` | Apply continuous red 10%, white 20% |
| `save 1` / `load 1` | Explicitly save/overwrite or load slot 1; does not run it |
| `l 1` / `r -1` | Turn left/right knob by −10 to +10 steps |
| `ok` / `back` | Press right/left knob; either stops a run |

`E` event and `S` status lines contain microsecond timestamp `t`, phase `p`, block `b`, pulse `n`, commanded red/white `r`/`w`, and worst scheduling lateness `late` in microseconds. Phases: 0 idle, 1 pulse, 2 background gap, 3 completed, 4 stopped, 5 timing fault. `dropped` in status counts event messages lost because serial output was already busy. Event timestamps are software observations; they are not measurements of the PWM pin or the lamp.

## Automated bench sequence

Close the monitor before running the script. By default it uses zero levels while checking timing/state reports. After confirming the driver range, specify low nonzero levels to check visible pulses:

```sh
~/.platformio/penv/bin/python tools/bench_smoke.py --port /dev/cu.YOUR_UNO \
  --pulse-red 10 --pulse-white 5 --background-red 0 --background-white 5
```

The script requires the diagnostic startup banner before sending commands. It runs three 100 ms pulses, then two 500 ms pulses, checks block/pulse counts, commanded levels, reported intervals and completion, then tests stopping in both on and gap phases. It logs reports in `build/`, leaves light off, and does not save/overwrite any EEPROM slot. It changes the current in-memory program. A passing report validates the software's reported sequence, not optical accuracy.

## Physical acceptance to record

- Startup/reset and zero levels: verify the lamp's actual state; verify red/white mapping and direction independently.
- LCD: read every menu and both rows; check for garbling, unwanted backlight changes, or interference during PWM updates.
- Knobs: check clockwise increase on both knobs, one menu step per detent, bounce, left-turn scale selection in editors, OK acceptance, Back cancellation, and both stop buttons. The left direction was reversed after the operator reported it was backwards.
- Range editing: in Gap select step 1m with the left knob, then reach exactly five minutes with slow right turns. Spin right quickly in time/count editors to check larger jumps, then pause or reverse to check precise correction. Menu movement and intensity changes must remain unaccelerated.
- Starting: confirm pulse count and check that Start program is highlighted. It should open review, then Start now runs from block 1. Back from review must return to the originating block/program menu without starting.
- Manual light: open Steady light, then turn left for red and right for white. Verify immediate independent dimming. OK should return home with the light held and ON visible; Back should switch off. Verify both settings reset to zero after a power cycle.
- Intensity previews: open a background or pulse level editor and verify its LIVE mixture. Back must discard the draft; OK must keep it. Either should end the preview. Changing a scale must not change the light or value by itself.
- Timing: verify 100 ms, 500 ms, 5 s, a minutes-long gap, and total multi-block duration. Compare pins and optical output with appropriate measurements.
- Countdown: remaining time must stay visible throughout pulses and gaps, with no alternating Stop prompt. Either button must still stop the run.
- Background: confirm it during every gap and after completion if selected. A zero background should be physically dark.
- Save/load: save distinct programs to slots, power-cycle, load, review values, then run. Confirm startup remains off.
- Stop: stop during pulse and background phases; verify both channels' off state. Confirm a finished background is extinguished when acknowledged.

Record results and measured frequencies/polarities in this repository after the instrument is available. Percentage settings require separate calibration if Shilo needs photon flux at the sample.
