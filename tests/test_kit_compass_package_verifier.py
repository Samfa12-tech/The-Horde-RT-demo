import importlib.util
import struct
import subprocess
import unittest
import tempfile
import zipfile
import zlib
from pathlib import Path
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "verify_kit_compass_package", ROOT / "tools" / "verify-kit-compass-package.py"
)
VERIFY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(VERIFY)
RESOURCE_TABLE = """Package name=com.samfa12.hordelanternrt id=7f
    type drawable id=02 entryCount=2
      resource 0x7f020006 drawable/kit_compass
        (nodpi) (file) res/Gt.png type=PNG
      resource 0x7f020007 drawable/other
        (hdpi) (file) res/Ab.png type=PNG
"""


def encode_rgba_png(width: int, height: int, pixels: bytes) -> bytes:
    def chunk(kind: bytes, body: bytes) -> bytes:
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)

    rows = b"".join(b"\0" + pixels[y * width * 4 : (y + 1) * width * 4] for y in range(height))
    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")


class KitCompassPackageVerifierTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.source = (ROOT / VERIFY.SOURCE_RELATIVE).read_bytes()
        _, _, cls.source_pixels = VERIFY.decode_rgba_png(cls.source)

    def test_pinned_north_and_east_frames_pass(self):
        VERIFY.verify_atlas(self.source, "source fixture")

    def test_lfs_pointer_is_rejected(self):
        pointer = b"version https://git-lfs.github.com/spec/v1\noid sha256:deadbeef\nsize 1129906\n"
        with self.assertRaisesRegex(ValueError, "expected 1129906 bytes|not a PNG"):
            VERIFY.verify_atlas(pointer, "pointer fixture")

    def test_apk_requires_a_resource_table(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "packaged.apk"
            with zipfile.ZipFile(path, "w") as archive:
                archive.writestr("res/drawable-nodpi/kit_compass.png", self.source)
            with self.assertRaisesRegex(ValueError, "resources.arsc"):
                VERIFY.extract_apk(path)

    def test_apk_uses_only_the_file_referenced_by_the_drawable(self):
        with tempfile.TemporaryDirectory() as directory, patch.object(VERIFY.subprocess, "run") as run:
            path = Path(directory) / "packaged.apk"
            aapt2 = Path(directory) / "aapt2"
            run.return_value = subprocess.CompletedProcess([], 0, RESOURCE_TABLE, "")
            with zipfile.ZipFile(path, "w") as archive:
                archive.writestr("resources.arsc", b"mock table consumed by aapt2")
                archive.writestr("res/drawable-nodpi/kit_compass.png", self.source)
            with self.assertRaisesRegex(ValueError, "res/Gt.png.*found 0"):
                VERIFY.extract_apk(path, aapt2)
            with zipfile.ZipFile(path, "a") as archive:
                archive.writestr("res/Gt.png", self.source)
            actual = VERIFY.extract_apk(path, aapt2)
            self.assertEqual(actual, self.source)
            self.assertEqual(run.call_args.args[0], [aapt2, "dump", "resources", path])

            run.return_value = subprocess.CompletedProcess([], 1, RESOURCE_TABLE, "invalid resource table")
            with self.assertRaisesRegex(ValueError, "aapt2.*invalid resource table"):
                VERIFY.extract_apk(path, aapt2)

            with zipfile.ZipFile(path, "a") as archive, self.assertWarnsRegex(UserWarning, "Duplicate name"):
                archive.writestr("res/Gt.png", b"second payload")
            run.return_value = subprocess.CompletedProcess([], 0, RESOURCE_TABLE, "")
            with self.assertRaisesRegex(ValueError, "res/Gt.png.*found 2"):
                VERIFY.extract_apk(path, aapt2)

    def test_resource_table_requires_an_exact_named_nodpi_mapping(self):
        alternatives = {
            "stripped name": RESOURCE_TABLE.replace("drawable/kit_compass", "drawable/a"),
            "duplicate name": RESOURCE_TABLE + RESOURCE_TABLE,
            "wrong density": RESOURCE_TABLE.replace("(nodpi)", "(hdpi)"),
            "qualified density": RESOURCE_TABLE.replace("(nodpi)", "(nodpi-v4)"),
            "reference instead of file": RESOURCE_TABLE.replace("(file) res/Gt.png type=PNG", "@0x7f020007"),
            "second value": RESOURCE_TABLE.replace("      resource 0x7f020007", "        (hdpi) (file) res/XX.png type=PNG\n      resource 0x7f020007"),
            "non-resource archive path": RESOURCE_TABLE.replace("res/Gt.png", "assets/Gt.png"),
            "path traversal": RESOURCE_TABLE.replace("res/Gt.png", "res/../Gt.png"),
        }
        for name, resource_table in alternatives.items():
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "drawable/kit_compass"):
                VERIFY.compass_resource_path(resource_table)
        self.assertEqual(VERIFY.compass_resource_path(RESOURCE_TABLE), "res/Gt.png")

    def test_android_crunch_normalizes_only_fully_transparent_rgb(self):
        pixels = bytearray(self.source_pixels)
        for alpha in range(3, len(pixels), 4):
            if pixels[alpha] == 0:
                pixels[alpha - 3 : alpha] = b"\0\0\0"
        self.assertNotEqual(pixels, self.source_pixels)
        width, height = VERIFY.EXPECTED_WIDTH, VERIFY.EXPECTED_HEIGHT
        VERIFY.verify_android_atlas(encode_rgba_png(width, height, pixels), self.source_pixels, "normalized fixture")

        visible_alpha = next(alpha for alpha in range(3, len(pixels), 4) if pixels[alpha] > 0)
        pixels[visible_alpha - 1] ^= 1
        with self.assertRaisesRegex(ValueError, "atlas RGBA differs"):
            VERIFY.verify_android_atlas(encode_rgba_png(width, height, pixels), self.source_pixels, "visible mutation")

    def test_plausible_wrong_sheet_is_rejected(self):
        width, height, pixels = VERIFY.decode_rgba_png(self.source)
        changed = bytearray(pixels)
        # Preserve a valid 1024x1024 RGBA atlas with recognizable N/E tiles,
        # but alter one compass in another cell as a plausible stale-sheet case.
        offset = (7 * 128 * width + 7 * 128) * 4 + 40
        changed[offset] ^= 1
        wrong_sheet = encode_rgba_png(width, height, bytes(changed))
        parsed_width, parsed_height, parsed_pixels = VERIFY.decode_rgba_png(wrong_sheet)
        self.assertEqual((parsed_width, parsed_height), (1024, 1024))
        self.assertNotEqual(parsed_pixels, pixels)
        with self.assertRaises(ValueError):
            VERIFY.verify_atlas(wrong_sheet, "plausible wrong-sheet fixture")


if __name__ == "__main__":
    unittest.main()
