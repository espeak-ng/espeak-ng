"""Check the actual archive against the staged files, including the Windows DLL."""

import struct
import sys
import unittest
from pathlib import Path
from zipfile import ZipFile


class PackageTests(unittest.TestCase):
	def test_archive(self):
		stage = output / "stage"
		manifest = (stage / "manifest.ini").read_text(encoding="utf-8")
		fields = {}
		for line in manifest.splitlines():
			key, value = line.split("=", 1)
			fields[key.strip()] = value.strip().strip('"')
		self.assertEqual(fields["name"], "espeakNGDev")
		self.assertEqual(fields["summary"], "eSpeak NG Development")
		self.assertRegex(fields["version"], r"^\d+\.\d+\.\d+-dev\.(local|[0-9a-f]{8,}(-dirty)?)$")
		self.assertEqual(fields["minimumNVDAVersion"], "2026.1")
		self.assertEqual(fields["lastTestedNVDAVersion"], "2026.3")
		with ZipFile(output / f"espeakNGDev-{fields['version']}.nvda-addon") as archive:
			self.assertIsNone(archive.testzip())
			files = {f.filename for f in archive.infolist() if not f.is_dir()}
			self.assertEqual(
				files, {p.relative_to(stage).as_posix() for p in stage.rglob("*") if p.is_file()}
			)
			for name in files:
				self.assertEqual(archive.read(name), (stage / name).read_bytes(), name)
			self.assertIn("manifest.ini", files)
			self.assertIn("COPYING", files)
			self.assertIn(f"doc/en/{fields['docFileName']}", files)
			driver = "synthDrivers/espeakNGDev/"
			self.assertIn(driver + "__init__.py", files)
			self.assertIn(driver + "_espeak.py", files)
			self.assertFalse(any("__pycache__" in name for name in files))
			self.assertEqual(
				{name for name in files if name.endswith(".dll")}, {driver + "espeak-ng-dev.dll"}
			)
			dll = archive.read(driver + "espeak-ng-dev.dll")
			self.assertEqual(dll[:2], b"MZ")
			offset = struct.unpack_from("<I", dll, 0x3C)[0]
			self.assertEqual(dll[offset : offset + 6], b"PE\0\0\x64\x86")  # AMD64
			self.assertNotIn(b"sonic.dll", dll.lower())
			for name in (
				"phondata",
				"phonindex",
				"phontab",
				"intonations",
				"en_dict",
				"ru_dict",
				"lang/zle/ru",
				"voices/!v/max",
				"voices/!v/Mr serious",
			):
				self.assertTrue(archive.read(driver + "espeak-ng-data/" + name))


if __name__ == "__main__":
	output = Path(sys.argv.pop(1))
	unittest.main()
