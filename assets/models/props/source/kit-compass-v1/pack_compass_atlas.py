"""Pack a verified 64-heading Blender render into the shared native HUD image."""
import argparse
import hashlib
import json
from pathlib import Path

from PIL import Image


def pack(frames, target):
    receipt = json.loads((frames / "render-receipt.json").read_bytes())
    blend = Path(__file__).with_name("portable-spherical-compass-v1.blend")
    if (receipt["frameCount"] != 64 or receipt["resolution"] != 128 or
            len(receipt["files"]) != 64 or
            receipt["sourceBlendSha256"] != hashlib.sha256(blend.read_bytes()).hexdigest()):
        raise ValueError("Expected the 64 original 128-pixel compass headings")

    atlas = Image.new("RGBA", (1024, 1024))
    for index, entry in enumerate(receipt["files"]):
        tile = frames / entry["name"]
        if (entry["headingDegrees"] != 360 * index / 64 or
                hashlib.sha256(tile.read_bytes()).hexdigest() != entry["sha256"]):
            raise ValueError(f"Incorrect heading source at {index}")
        with Image.open(tile) as icon:
            if icon.mode != "RGBA" or icon.size != (128, 128):
                raise ValueError(f"Incorrect tile format at {index}")
            atlas.paste(icon, ((index % 8) * 128, (index // 8) * 128))
    target.parent.mkdir(parents=True, exist_ok=True)
    atlas.save(target, optimize=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("frames", type=Path)
    parser.add_argument("target", type=Path)
    args = parser.parse_args()
    pack(args.frames, args.target)
