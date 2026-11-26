"""Require an explicitly selected port for uploads; never choose another board automatically."""
Import("env")
from SCons.Script import COMMAND_LINE_TARGETS


if "upload" in COMMAND_LINE_TARGETS:
    if not env.GetProjectOption("upload_port", None) and not env.get("UPLOAD_PORT"):
        raise RuntimeError("Select the identified Uno explicitly: pio run -e uno -t upload --upload-port /dev/cu.YOUR_UNO")
