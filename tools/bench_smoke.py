#!/usr/bin/env python3
"""Exercise an already-flashed diagnostic Uno and record its software transition reports."""
import argparse
from datetime import datetime, timezone
from pathlib import Path
import time


def fields(line):
    return {key: int(value) for key, value in (word.split("=", 1) for word in line.split()[1:])}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True)
    parser.add_argument("--pulse-red", type=int, default=0)
    parser.add_argument("--pulse-white", type=int, default=0)
    parser.add_argument("--background-red", type=int, default=0)
    parser.add_argument("--background-white", type=int, default=0)
    parser.add_argument("--log", type=Path)
    args = parser.parse_args()
    levels = (args.pulse_red, args.pulse_white, args.background_red, args.background_white)
    if any(not 0 <= value <= 100 for value in levels):
        parser.error("light levels must be between 0 and 100")
    try:
        import serial
    except ImportError:
        raise SystemExit("Run with ~/.platformio/penv/bin/python, which includes pyserial.")
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    log_path = args.log or Path(__file__).resolve().parents[1] / "build" / f"bench-{stamp}.log"
    log_path.parent.mkdir(parents=True, exist_ok=True)
    with log_path.open("x") as log, serial.Serial(args.port, 38400, timeout=0.1, write_timeout=1) as port:
        events = []

        def read():
            line = port.readline().decode("ascii", errors="replace").strip()
            if line:
                log.write(f"{time.monotonic():.6f} < {line}\n")
                log.flush()
                if line.startswith("E "):
                    events.append(fields(line))
            return line

        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            if "Light-Pulse diagnostic v1" in read():
                break
        else:
            raise RuntimeError("Expected diagnostic firmware banner was not received; no commands sent.")

        def command(text, prefix="OK"):
            log.write(f"{time.monotonic():.6f} > {text}\n")
            port.write((text + "\n").encode("ascii"))
            deadline = time.monotonic() + 3
            while time.monotonic() < deadline:
                line = read()
                if line.startswith("ERR"):
                    raise RuntimeError(f"{text}: {line}")
                if line.startswith(prefix):
                    return line
            raise RuntimeError(f"Timed out waiting for {text}")

        try:
            command("stop")
            command("blocks 2")
            command(f"bg {args.background_red} {args.background_white}")
            command("end 1")
            command(f"block 1 {args.pulse_red} {args.pulse_white} 100 200 3")
            command(f"block 2 {args.pulse_red} {args.pulse_white} 500 1000 2")
            command("screen", "LCD|")
            command("status", "S ")
            events.clear()
            command("start")
            deadline = time.monotonic() + 7
            while time.monotonic() < deadline:
                read()
                if events and events[-1]["p"] in (3, 5):
                    break
            status = fields(command("status", "S "))
            expected_phases = [1, 2, 1, 2, 1, 2, 1, 2, 1, 3]
            relevant = [event for event in events if event["p"] != 4]
            if [event["p"] for event in relevant] != expected_phases:
                raise AssertionError(f"Unexpected/missing phase events: {relevant}")
            expected_pulses = [(1, 1), (1, 2), (1, 3), (2, 1), (2, 2)]
            if [(e["b"], e["n"]) for e in relevant if e["p"] == 1] != expected_pulses:
                raise AssertionError("Block or pulse count mismatch")
            for event in relevant:
                expected = levels[:2] if event["p"] == 1 else levels[2:]
                if (event["r"], event["w"]) != expected:
                    raise AssertionError(f"Output command mismatch: {event}")
            intervals = [100, 200, 100, 200, 100, 200, 500, 1000, 500]
            for previous, current, expected in zip(relevant, relevant[1:], intervals):
                actual_ms = ((current["t"] - previous["t"]) & 0xFFFFFFFF) / 1000
                if abs(actual_ms - expected) > 10:
                    raise AssertionError(f"Reported interval {actual_ms} ms, expected {expected} ms")
            if status["p"] != 3 or status["late"] > 5000 or status["dropped"]:
                raise AssertionError(f"Run status is not clean: {status}")
            command("stop")
            status = fields(command("status", "S "))
            if status["r"] or status["w"]:
                raise AssertionError("Stop did not command both channels off")
            # verify a stop during a long on-phase, then during the background gap
            for wait_for in (1, 2):
                command("blocks 1")
                command(f"block 1 {args.pulse_red} {args.pulse_white} 1000 1000 2")
                events.clear()
                command("start")
                deadline = time.monotonic() + 3
                while not any(event["p"] == wait_for for event in events) and time.monotonic() < deadline:
                    read()
                if not any(event["p"] == wait_for for event in events):
                    raise AssertionError("Expected phase before stop was not observed")
                command("stop")
                status = fields(command("status", "S "))
                if status["p"] != 4 or status["r"] or status["w"]:
                    raise AssertionError("Stop failed")
            print(f"PASS: two blocks, 100 ms and 500 ms pulses, background, counts, completion, and stop in both phases. Log: {log_path}")
            print("These are firmware reports. Check the lamp/LCD at the bench; measure electrical/optical timing independently.")
        finally:
            port.write(b"stop\n")
            port.flush()


if __name__ == "__main__":
    main()
