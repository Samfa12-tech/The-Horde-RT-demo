#!/usr/bin/env python3
"""Verify the pinned Kit compass atlas in source and assembled packages."""

from __future__ import annotations

import argparse
import ctypes
import hashlib
import os
import re
import shutil
import struct
import subprocess
import sys
import zipfile
import zlib
from pathlib import Path


SOURCE_RELATIVE = Path("android/app/src/main/res/drawable-nodpi/kit_compass.png")
EXPECTED_SIZE = 1_129_906
EXPECTED_SHA256 = "7e3fe465cf83275f6352a114712d3f436aaeee48fa0535d167a89839e961b023"
EXPECTED_WIDTH = EXPECTED_HEIGHT = 1024
TILE_SIZE = 128
EXPECTED_NORTH_TILE_SHA256 = "c454b05cd1097f9ba2c3c874d16e5b3abaf175d6d3191957101f4b734867ad77"
EXPECTED_EAST_TILE_SHA256 = "95cdea7434c950c1ebfcee946a630ae47c8a878cc77919c469397c5a0b146fa7"
WINDOWS_COMPASS_RESOURCE_ID = 202
ANDROID_COMPASS_RESOURCE = "drawable/kit_compass"


def _chunks(data: bytes):
    if not data.startswith(b"\x89PNG\r\n\x1a\n"):
        raise ValueError("payload is not a PNG (an LFS pointer is not an image)")
    offset = 8
    while offset < len(data):
        if offset + 12 > len(data):
            raise ValueError("truncated PNG chunk")
        length = struct.unpack_from(">I", data, offset)[0]
        kind = data[offset + 4 : offset + 8]
        end = offset + 12 + length
        if end > len(data):
            raise ValueError("truncated PNG chunk data")
        body = data[offset + 8 : offset + 8 + length]
        expected_crc = struct.unpack_from(">I", data, offset + 8 + length)[0]
        if zlib.crc32(kind + body) & 0xFFFFFFFF != expected_crc:
            raise ValueError("PNG chunk checksum mismatch")
        yield kind, body
        offset = end
        if kind == b"IEND":
            if offset != len(data):
                raise ValueError("unexpected trailing bytes after PNG IEND")
            return
    raise ValueError("PNG has no IEND chunk")


def decode_rgba_png(data: bytes) -> tuple[int, int, bytes]:
    """Decode the atlas PNG with stdlib only; accepts its 8-bit RGBA format."""
    width = height = bit_depth = color_type = interlace = None
    compressed = bytearray()
    saw_ihdr = False
    saw_iend = False
    for kind, body in _chunks(data):
        if kind == b"IHDR":
            if saw_ihdr or len(body) != 13:
                raise ValueError("invalid PNG IHDR")
            width, height, bit_depth, color_type, compression, filtering, interlace = struct.unpack(">IIBBBBB", body)
            if compression != 0 or filtering != 0:
                raise ValueError("unsupported PNG compression or filter method")
            saw_ihdr = True
        elif kind == b"IDAT":
            if not saw_ihdr:
                raise ValueError("PNG IDAT precedes IHDR")
            compressed.extend(body)
        elif kind == b"IEND":
            if body:
                raise ValueError("invalid PNG IEND")
            saw_iend = True
        else:
            raise ValueError(f"unexpected compass PNG chunk {kind!r}")
    if not saw_ihdr or not compressed or not saw_iend:
        raise ValueError("PNG is missing required chunks")
    if bit_depth != 8 or color_type != 6 or interlace != 0:
        raise ValueError("expected non-interlaced 8-bit RGBA PNG")
    if (width, height) != (EXPECTED_WIDTH, EXPECTED_HEIGHT):
        raise ValueError(f"expected 1024x1024, got {width}x{height}")

    stride = width * 4
    expected_bytes = height * (stride + 1)
    decoder = zlib.decompressobj()
    decoded = decoder.decompress(compressed, expected_bytes + 1)
    if len(decoded) != expected_bytes or not decoder.eof or decoder.unused_data:
        raise ValueError("PNG decompressed row data has an unexpected length")
    pixels = bytearray(height * stride)
    prev = bytearray(stride)
    src = 0
    for y in range(height):
        filt = decoded[src]
        src += 1
        row = bytearray(decoded[src : src + stride])
        src += stride
        for i in range(stride):
            a = row[i - 4] if i >= 4 else 0
            b = prev[i]
            c = prev[i - 4] if i >= 4 else 0
            if filt == 1:
                row[i] = (row[i] + a) & 0xFF
            elif filt == 2:
                row[i] = (row[i] + b) & 0xFF
            elif filt == 3:
                row[i] = (row[i] + ((a + b) >> 1)) & 0xFF
            elif filt == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                predictor = a if pa <= pb and pa <= pc else b if pb <= pc else c
                row[i] = (row[i] + predictor) & 0xFF
            elif filt != 0:
                raise ValueError(f"unsupported PNG row filter {filt}")
        start = y * stride
        pixels[start : start + stride] = row
        prev = row
    return width, height, bytes(pixels)


def _tile_bytes(pixels: bytes, x: int, y: int) -> bytes:
    rows = []
    for row in range(y, y + TILE_SIZE):
        start = (row * EXPECTED_WIDTH + x) * 4
        rows.append(pixels[start : start + TILE_SIZE * 4])
    return b"".join(rows)


def _heading_hashes(pixels: bytes) -> tuple[str, str]:
    north = hashlib.sha256(_tile_bytes(pixels, 0, 0)).hexdigest()
    east = hashlib.sha256(_tile_bytes(pixels, 0, 2 * TILE_SIZE)).hexdigest()
    return north, east


def verify_atlas(data: bytes, label: str) -> bytes:
    if len(data) != EXPECTED_SIZE:
        raise ValueError(f"{label}: expected {EXPECTED_SIZE} bytes, got {len(data)}")
    actual_hash = hashlib.sha256(data).hexdigest()
    if actual_hash != EXPECTED_SHA256:
        raise ValueError(f"{label}: atlas SHA-256 mismatch: {actual_hash}")
    _, _, pixels = decode_rgba_png(data)
    north, east = _heading_hashes(pixels)
    if north == east:
        raise ValueError(f"{label}: north and east frames are indistinguishable")
    if (north, east) != (EXPECTED_NORTH_TILE_SHA256, EXPECTED_EAST_TILE_SHA256):
        raise ValueError(f"{label}: pinned north/east frame pixels do not match")
    return pixels


def verify_android_atlas(data: bytes, source_pixels: bytes, label: str) -> None:
    _, _, pixels = decode_rgba_png(data)
    if pixels != source_pixels:
        # AAPT2's release PNG crunch clears RGB values behind fully transparent pixels.
        crunched_source = bytearray(source_pixels)
        for alpha in range(3, len(crunched_source), 4):
            if crunched_source[alpha] == 0:
                crunched_source[alpha - 3 : alpha] = b"\0\0\0"
        if pixels != crunched_source:
            raise ValueError(f"{label}: atlas RGBA differs from the pinned source and its AAPT2-normalized pixels")
    north, east = _heading_hashes(pixels)
    if north == east:
        raise ValueError(f"{label}: north and east frames are indistinguishable")


def find_aapt2() -> Path:
    roots = [Path(os.environ[name]) for name in ("ANDROID_HOME", "ANDROID_SDK_ROOT") if os.environ.get(name)]
    if sys.platform == "win32" and os.environ.get("LOCALAPPDATA"):
        roots.append(Path(os.environ["LOCALAPPDATA"]) / "Android" / "Sdk")
    elif sys.platform == "darwin":
        roots.append(Path.home() / "Library" / "Android" / "sdk")
    elif sys.platform.startswith("linux"):
        roots.append(Path.home() / "Android" / "Sdk")

    executable = "aapt2.exe" if sys.platform == "win32" else "aapt2"
    for sdk in roots:
        installed = [
            (tuple(map(int, tool.parent.name.split("."))), tool)
            for tool in (sdk / "build-tools").glob(f"*/{executable}")
            if re.fullmatch(r"[0-9]+(?:\.[0-9]+)+", tool.parent.name) and tool.is_file()
        ]
        if installed:
            return max(installed)[1]
    if command := shutil.which(executable):
        return Path(command)
    raise ValueError("Android SDK aapt2 not found. Set ANDROID_HOME or supply --aapt2.")


def compass_resource_path(resources: str) -> str:
    lines = resources.splitlines()
    declaration = re.compile(rf"(\s*)resource 0x[0-9a-fA-F]{{8}}\s+{ANDROID_COMPASS_RESOURCE}(?:\s.*)?")
    matches = [(index, len(entry[1])) for index, line in enumerate(lines) if (entry := declaration.fullmatch(line))]
    if len(matches) != 1:
        raise ValueError(f"resource table must contain exactly one {ANDROID_COMPASS_RESOURCE}; found {len(matches)}")

    index, indent = matches[0]
    values = []
    for line in lines[index + 1 :]:
        if not line.strip():
            continue
        if len(line) - len(line.lstrip()) <= indent:
            break
        values.append(line.strip())
    diagnostic = f"{ANDROID_COMPASS_RESOURCE} must map to exactly one nodpi PNG file"
    if len(values) != 1:
        raise ValueError(diagnostic)
    mapping = re.fullmatch(r"\(nodpi\) \(file\) (res/(?:[\w.-]+/)*[\w.-]+\.png) type=PNG", values[0], re.ASCII)
    if mapping is None or any(part in {".", ".."} for part in mapping[1].split("/")):
        raise ValueError(diagnostic)
    return mapping[1]


def extract_apk(apk_path: Path, aapt2: Path | None = None) -> bytes:
    with zipfile.ZipFile(apk_path) as apk:
        if apk.namelist().count("resources.arsc") != 1:
            raise ValueError(f"{apk_path}: APK must contain exactly one resources.arsc")
        result = subprocess.run(
            [aapt2 or find_aapt2(), "dump", "resources", apk_path],
            capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=60, check=False,
        )
        if result.returncode or result.stderr.strip():
            raise ValueError(f"{apk_path}: aapt2 could not read the resource table: {result.stderr.strip()}")
        resource_path = compass_resource_path(result.stdout)
        matches = [item for item in apk.infolist() if item.filename == resource_path]
        if len(matches) != 1:
            raise ValueError(f"{apk_path}: mapped compass file {resource_path} must have exactly one ZIP entry; found {len(matches)}")
        return apk.read(matches[0])


def extract_windows_resource(exe_path: Path) -> bytes:
    if sys.platform != "win32":
        raise RuntimeError("Windows RCDATA extraction requires Windows")
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel32.LoadLibraryExW.argtypes = (ctypes.c_wchar_p, ctypes.c_void_p, ctypes.c_uint32)
    kernel32.LoadLibraryExW.restype = ctypes.c_void_p
    kernel32.FindResourceW.argtypes = (ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p)
    kernel32.FindResourceW.restype = ctypes.c_void_p
    kernel32.SizeofResource.argtypes = (ctypes.c_void_p, ctypes.c_void_p)
    kernel32.SizeofResource.restype = ctypes.c_uint32
    kernel32.LoadResource.argtypes = (ctypes.c_void_p, ctypes.c_void_p)
    kernel32.LoadResource.restype = ctypes.c_void_p
    kernel32.LockResource.argtypes = (ctypes.c_void_p,)
    kernel32.LockResource.restype = ctypes.c_void_p
    kernel32.FreeLibrary.argtypes = (ctypes.c_void_p,)
    kernel32.FreeLibrary.restype = ctypes.c_int

    module = kernel32.LoadLibraryExW(str(exe_path), None, 0x00000002 | 0x00000020)
    if not module:
        raise ctypes.WinError(ctypes.get_last_error(), f"LoadLibraryExW failed for {exe_path}")
    try:
        resource = kernel32.FindResourceW(module, ctypes.c_void_p(WINDOWS_COMPASS_RESOURCE_ID), ctypes.c_void_p(10))
        if not resource:
            raise ctypes.WinError(ctypes.get_last_error(), "Windows executable has no compass RCDATA resource #202")
        size = kernel32.SizeofResource(module, resource)
        loaded = kernel32.LoadResource(module, resource)
        address = kernel32.LockResource(loaded) if loaded else None
        if not size or not address:
            raise ctypes.WinError(ctypes.get_last_error(), "Windows compass RCDATA resource is empty")
        return ctypes.string_at(address, size)
    finally:
        kernel32.FreeLibrary(module)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, nargs="?", const=Path(__file__).resolve().parents[1] / SOURCE_RELATIVE, help="source atlas (defaults to repository Android resource)")
    parser.add_argument("--apk", type=Path, help="assembled Android APK to inspect")
    parser.add_argument("--aapt2", type=Path, help="Android SDK aapt2 executable for APK resource-table verification")
    parser.add_argument("--exe", type=Path, help="assembled Windows EXE to inspect")
    args = parser.parse_args()
    if not args.source and not args.apk and not args.exe:
        parser.error("provide at least one of --source, --apk or --exe")

    repo_root = Path(__file__).resolve().parent.parent
    source_path = args.source or (repo_root / SOURCE_RELATIVE)
    try:
        source = source_path.read_bytes()
        source_pixels = verify_atlas(source, f"source {source_path}")
        print(f"PASS source atlas: {len(source)} bytes, SHA-256 {EXPECTED_SHA256}, 1024x1024, distinct pinned N/E frames")
        if args.apk:
            packaged = extract_apk(args.apk, args.aapt2)
            verify_android_atlas(packaged, source_pixels, f"APK {args.apk}")
            print(f"PASS APK {ANDROID_COMPASS_RESOURCE} (nodpi): {args.apk}, {len(packaged)} bytes, SHA-256 {hashlib.sha256(packaged).hexdigest()}, equivalent pinned RGBA and distinct N/E frames")
        if args.exe:
            verify_atlas(extract_windows_resource(args.exe), f"Windows EXE {args.exe}")
            print(f"PASS Windows compass RCDATA #202: {args.exe}")
    except (OSError, ValueError, zipfile.BadZipFile, RuntimeError, subprocess.TimeoutExpired, zlib.error) as exc:
        print(f"FAIL compass package verification: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
