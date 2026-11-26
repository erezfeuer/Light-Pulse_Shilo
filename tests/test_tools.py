"""Exercise upload selection and backup validation without opening a serial port."""
import contextlib
import importlib.util
import io
import json
from pathlib import Path
import sys
import tempfile
import types
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("backup_uno", ROOT / "tools" / "backup_uno.py")
backup = importlib.util.module_from_spec(spec)
spec.loader.exec_module(backup)


class ToolTests(unittest.TestCase):
    def guard(self, targets, port=None):
        class Environment(dict):
            def GetProjectOption(self, key, default):
                return default
        environment = Environment(UPLOAD_PORT=port)
        script = types.ModuleType("SCons.Script")
        script.COMMAND_LINE_TARGETS = targets
        with patch.dict(sys.modules, {"SCons": types.ModuleType("SCons"), "SCons.Script": script}):
            exec((ROOT / "tools" / "upload_guard.py").read_text(), {"Import": lambda _: None, "env": environment})

    def test_upload_requires_explicit_port(self):
        self.guard(["buildprog"])
        self.guard(["upload"], "/dev/cu.identified-uno")
        with self.assertRaises(RuntimeError):
            self.guard(["upload"])

    def perform_backup(self, destination, mismatch=False, fail=False, alias=False):
        def fake_run(command, **kwargs):
            self.assertIn("-n", command)
            self.assertIn("-D", command)
            self.assertNotIn("-F", command)
            self.assertNotIn("-e", command)
            for index, value in enumerate(command):
                if value != "-U":
                    continue
                memory, operation, filename, format_ = command[index + 1].split(":")
                self.assertEqual(operation, "r")
                self.assertEqual(format_, "r")
                content = bytes(range(256)) * (128 if memory == "flash" else 4)
                if memory == "eeprom" and not alias:
                    content = b'\xff' * 1024
                if mismatch and filename.endswith("flash-2.bin"):
                    content = bytes([1]) + content[1:]
                Path(filename).write_bytes(content)
            return types.SimpleNamespace(returncode=1 if fail else 0, stdout="", stderr="test read")
        args = ["backup_uno.py", "--port", "/dev/cu.test-only", "--output", str(destination)]
        with patch.object(sys, "argv", args), patch.object(backup.subprocess, "run", fake_run), contextlib.redirect_stdout(io.StringIO()):
            backup.main()

    def test_matching_backup_manifest(self):
        with tempfile.TemporaryDirectory() as directory:
            destination = Path(directory) / "backup"
            self.perform_backup(destination)
            manifest = json.loads((destination / "manifest.json").read_text())
            self.assertTrue(manifest["verified"])
            self.assertEqual(manifest["files"]["flash"]["bytes"], 32768)
            self.assertEqual(manifest["files"]["eeprom"]["bytes"], 1024)

    def test_mismatched_backup_not_verified(self):
        with tempfile.TemporaryDirectory() as directory:
            destination = Path(directory) / "backup"
            with self.assertRaises(SystemExit):
                self.perform_backup(destination, mismatch=True)
            self.assertFalse(json.loads((destination / "manifest.json").read_text())["verified"])

    def test_failed_backup_not_verified(self):
        with tempfile.TemporaryDirectory() as directory:
            destination = Path(directory) / "backup"
            with self.assertRaises(SystemExit):
                self.perform_backup(destination, fail=True)
            self.assertFalse(json.loads((destination / "manifest.json").read_text())["verified"])

    def test_eeprom_flash_alias_rejected(self):
        with tempfile.TemporaryDirectory() as directory:
            destination = Path(directory) / "backup"
            with self.assertRaises(SystemExit):
                self.perform_backup(destination, alias=True)
            manifest = json.loads((destination / "manifest.json").read_text())
            self.assertTrue(manifest["flash_verified"])
            self.assertFalse(manifest["eeprom_verified"])
            self.assertFalse(manifest["verified"])


if __name__ == "__main__":
    unittest.main()
