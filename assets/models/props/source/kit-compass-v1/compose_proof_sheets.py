"""Composite transparent N/E/S/W proofs over the specified HUD-dark background."""
from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parent
for size in (56, 80):
    sheet = Image.new("RGBA", (size*4, size), (32, 36, 42, 255))
    for index, heading in enumerate(("north", "east", "south", "west")):
        tile = Image.open(root/f"proofs-{size}"/f"compass-{heading}-{size}.png").convert("RGBA")
        sheet.alpha_composite(tile, (index*size, 0))
    sheet.convert("RGB").save(root/f"proofs-{size}"/f"contact-cardinals-{size}-dark.png")
