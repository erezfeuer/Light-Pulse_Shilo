# Experiment and interface brief

## First protocol to implement

Keep manual red/white dimming. In pulse mode let the researcher set on-time, off-time, number of pulses and the light level for each color during a pulse. Start on an explicit user action; show the current phase and pulse index. A simple candidate is one second of red at 60%, followed by two seconds dark, repeated for 20 pulses. Examples from discussion are illustrative settings rather than experimental requirements.

For an initial implementation, define a gap as the interval from the end of one pulse to the start of the next. Show seconds or milliseconds explicitly. Decide and document the behavior at Start, Stop, and after the final pulse. One sensible default is to turn both channels off immediately when stopped or after the final on-phase, with no extra gap included in the run time. Example with 20 one-second pulses and 19 two-second gaps: 58 seconds from first onset to final offset. An initial delay, final dark hold or return to manual/background illumination can be added if the experiment requires it.

## Other protocols discussed

| Idea | Example | What to ask |
| --- | --- | --- |
| Background illumination | Red pulses on a constant white background | Should the two channels have individually defined levels in each phase? Should white be independently pulseable? |
| Changing intensity between pulses | Six 1 s pulses at 20, 30, 40, 50, 60 and 70%, with 2 s dark gaps | Is linear interpolation between first/last values sufficient? |
| Changing duration between pulses | 100, 200, 300, 400, then 500 ms at fixed intensity | Is the inter-pulse gap fixed, or is onset-to-onset period fixed? |
| Changing intensity within one pulse | Ramp red from 20 to 70% during a one-second exposure | Required update rate, timing accuracy, and rising/falling shape? |
| Reusing a protocol | Save to slot; later load, review and run it | Number of slots, names, and which parameters to persist? |
| Recording a run | Store settings and actual phase transition times; optional download | Is a run log needed? Is the colleague asking for measured light or commanded levels? |

If interpolating across N pulses, include both endpoints for N > 1. Decide what a single-pulse ramp does (e.g. use the start value) and avoid division by zero. Timing and intensity ramps across multiple pulses and ramps within a single pulse are different features. Implement what the researcher intends.

## Operator interface and storage

Two existing rotary encoders plus their push switches are sufficient. One possible design uses one knob to select a parameter and the other to edit it. Keep the useful fine/coarse switch when practical. Suggested parameters: red level, white level, on-time, off-time and pulse count. During a run show e.g. “Pulse 7 of 20” and “Light ON”, and give Stop an accessible action. Decide what happens to knob edits while running; keep the active protocol reproducible. For scientific runs a nonblocking state machine lets the operator stop mid-pulse without delaying timing for a full exposure. Update the display separately from timing.

The classic Uno has 1 KB of nonvolatile EEPROM. Ten example 24-byte records would take 240 bytes; this was a sizing illustration. Explicit Save avoids rewriting on every encoder tick. If persistent slots are implemented, account for versioning, uninitialized memory and interrupted writes. A browser UI, Wi-Fi access point and downloadable logs were discussed as options if the researcher wants them. ESP32 GPIO uses 3.3 V; the existing Uno uses 5 V. Verify driver input thresholds, shield/encoder pull-ups and any level translation before a board swap. A fixed set of bench protocols can live entirely on the Uno.

## Bench sequence and acceptance

1. Preserve a working reference. Keep the original board for A/B comparison and use a second Uno, or read and verify a backup of accessible flash and EEPROM before uploading to the original. A binary backup preserves machine code; an editable source requires the engineer's matching sketch. No backup has yet been made. The original Uno also has wires soldered near its power jack; account for how the spare will be powered during comparison.
2. With power and USB disconnected, identify the two yellow wire endpoints by continuity and label them. Check the stock shield's D10 backlight connection on this unit. Inspect the physical driver connections before assuming active-high or active-low.
3. With the original controller operating, measure on the Uno logic side relative to verified logic ground. Keep one color fixed and step the other through 0, 25, 50, 75, 100% using the working controls. Repeat with colors swapped. Record pin, waveform frequency, duty, polarity and optical response. Pay attention to startup, shutdown and any display/backlight interaction. Leave external supply adjustment settings as found.
4. Reproduce manual dimming on the spare. Begin with a verified range; do not infer the safe driver command, active polarity or attainable brightness from a file initializer. Confirm that changing red leaves white stable, and vice versa.
5. Exercise a one-pulse run, a short multi-pulse run, and stopping during both on and off phases. Verify pulse count, gap definition, final state and timing over a full run; compare observed values to the colleague's required precision. Validate optional ramps and save/load only when in scope.
6. For light at the sample use a photodiode and oscilloscope to check the optical waveform, true dark interval and latency. For absolute photon flux, calibrate red and white at the sample position with an appropriate calibrated sensor. A setting of 50% is a PWM command; assigning it a PPFD requires measurement.

Ask for one real protocol sketched as intensity versus time for each color. Establish shortest and longest pulse/gap, number of cycles, needed accuracy, background light, synchronization trigger, end state and whether the experiment needs a saved recipe or a time-stamped log. Those answers determine whether millisecond timing and a local menu are sufficient.
