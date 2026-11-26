#!/usr/bin/env python3
"""Read flash and EEPROM twice from an explicitly identified Uno; never write the MCU."""
import argparse
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import subprocess


def main():
    root = Path(__file__).resolve().parents[1]
    package = Path.home() / ".platformio" / "packages" / "tool-avrdude"
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True)
    parser.add_argument("--avrdude", type=Path, default=package / "avrdude")
    parser.add_argument("--config", type=Path, default=package / "avrdude.conf")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    destination = args.output or root / "backups" / stamp
    destination.mkdir(parents=True, exist_ok=False)
    records = {"port": args.port, "created_utc": stamp, "verified": False, "files": {}}
    manifest = destination / "manifest.json"
    manifest.write_text(json.dumps(records, indent=2) + "\n")
    base = [str(args.avrdude), "-C", str(args.config), "-p", "atmega328p", "-c", "arduino",
            "-P", args.port, "-b", "115200", "-D", "-n"]
    for attempt in (1, 2):
        command = base.copy()
        for memory in ("flash", "eeprom"):
            command += ["-U", f"{memory}:r:{destination / f'{memory}-{attempt}.bin'}:r"]
        result = subprocess.run(command, text=True, capture_output=True)
        (destination / f"read-{attempt}.log").write_text(result.stdout + result.stderr)
        if result.returncode:
            raise SystemExit(f"Read {attempt} failed; see {destination}. No firmware was written. Some bootloaders do not support EEPROM readback; use a spare Uno or an ISP reader if needed.")
    for memory, length in (("flash", 32768), ("eeprom", 1024)):
        first = (destination / f"{memory}-1.bin").read_bytes()
        second = (destination / f"{memory}-2.bin").read_bytes()
        if len(first) != length or first != second:
            raise SystemExit(f"{memory} readback mismatch or unexpected size; backup is NOT verified: {destination}")
        if memory == "flash" and len(set(first)) == 1:
            raise SystemExit(f"Flash readback is uniform; backup is NOT verified: {destination}")
        records["files"][memory] = {"bytes": length, "sha256": hashlib.sha256(first).hexdigest()}
    records["flash_verified"] = True
    flash = (destination / "flash-1.bin").read_bytes()
    eeprom = (destination / "eeprom-1.bin").read_bytes()
    records["eeprom_verified"] = eeprom != flash[:1024]
    records["verified"] = records["eeprom_verified"]
    records["meaning"] = "Two identical readbacks; restoration and bootloader EEPROM support have not been physically verified."
    if not records["eeprom_verified"]:
        records["meaning"] = "Flash readback verified twice. EEPROM readback aliases the first 1024 flash bytes and is NOT a valid EEPROM backup."
    manifest.write_text(json.dumps(records, indent=2) + "\n")
    if not records["eeprom_verified"]:
        raise SystemExit(f"Flash backup verified at {destination}; EEPROM backup INVALID (bootloader returned flash data). No firmware or EEPROM was written.")
    print(f"Two matching flash/EEPROM readbacks saved to {destination}")
    print("This preserves binary data, not editable Arduino source. No firmware was written.")


if __name__ == "__main__":
    main()
