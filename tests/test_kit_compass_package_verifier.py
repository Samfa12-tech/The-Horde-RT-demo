import importlib.util
import struct
import unittest
import tempfile
import zipfile
import zlib
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "verify_kit_compass_package", ROOT / "tools" / "verify-kit-compass-package.py"
)
VERIFY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(VERIFY)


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

    def test_pinned_north_and_east_frames_pass(self):
        VERIFY.verify_atlas(self.source, "source fixture")

    def test_lfs_pointer_is_rejected(self):
        pointer = b"version https://git-lfs.github.com/spec/v1\noid sha256:deadbeef\nsize 1129906\n"
        with self.assertRaisesRegex(ValueError, "expected 1129906 bytes|not a PNG"):
            VERIFY.verify_atlas(pointer, "pointer fixture")

    def test_apk_requires_the_drawable_resource(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "packaged.apk"
            with zipfile.ZipFile(path, "w") as archive:
                archive.writestr("assets/kit_compass.png", self.source)
            with self.assertRaisesRegex(ValueError, "nodpi"):
                VERIFY.extract_apk(path)
            with zipfile.ZipFile(path, "a") as archive:
                archive.writestr("res/drawable-nodpi-v4/kit_compass.png", self.source)
            self.assertEqual(VERIFY.extract_apk(path), self.source)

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
