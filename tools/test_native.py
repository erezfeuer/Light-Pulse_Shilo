#!/usr/bin/env python3
"""Compile and run the portable firmware tests with memory/undefined-behavior checks."""
from pathlib import Path
import os
import shutil
import subprocess

root = Path(__file__).resolve().parents[1]
build = root / "build" / "native"
build.mkdir(parents=True, exist_ok=True)
compiler = os.environ.get("CXX") or shutil.which("clang++") or shutil.which("g++")
if not compiler:
    raise SystemExit("A C++ compiler is required (clang++ or g++).")
core = root / "lib" / "LightPulse" / "src"
base_command = [compiler, "-std=c++11", "-Wall", "-Wextra", "-Werror", "-g", "-O1",
           "-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-I", str(core),
           *map(str, sorted(core.glob("*.cpp")))]
for name, extra in [
    ("test_native", []),
    ("test_diagnostics", ["-DLP_SERIAL_DIAGNOSTICS=1", "-I", str(root / "tests" / "stubs"),
                          "-I", str(root / "firmware" / "light_pulse"),
                          str(root / "firmware" / "light_pulse" / "Diagnostics.cpp")]),
]:
    command = base_command + extra + [str(root / "tests" / f"{name}.cpp"), "-o", str(build / name)]
    subprocess.run(command, check=True)
    subprocess.run([str(build / name)], check=True)
