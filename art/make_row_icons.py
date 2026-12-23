"""The pictures of Queue, All songs and Liked in the quick menu: 192 x 192 JPEGs, as bytes for the plugin."""
import io
import math
import os
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "third_party", "shell-companion", "ps4", "bgm", "row_icons.h")
SIZE, SCALE = 192, 4
BIG = SIZE * SCALE


def blend(a, b, t):
    return tuple(round(x + (y - x) * t) for x, y in zip(a, b))


def lava(top, middle, bottom):
    small = Image.new("RGB", (SIZE, SIZE))
    dots = small.load()
    for y in range(SIZE):
        for x in range(SIZE):
            t = (0.35 * x + 0.65 * y) / (SIZE - 1)
            dots[x, y] = blend(top, middle, t * 2) if t < 0.5 else blend(middle, bottom, t * 2 - 1)
    return small.resize((BIG, BIG), Image.BICUBIC)


def queue(draw):
    s = SCALE
    for y, left in ((48, 44), (82, 44), (123, 100)):
        draw.rounded_rectangle((left * s, y * s, 148 * s, (y + 14) * s), radius=7 * s, fill=255)
    draw.polygon([(46 * s, 109 * s), (46 * s, 151 * s), (82 * s, 130 * s)], fill=255)


def songs(draw):
    s = SCALE
    draw.ellipse((44 * s, 116 * s, 84 * s, 148 * s), fill=255)
    draw.ellipse((108 * s, 102 * s, 148 * s, 134 * s), fill=255)
    draw.rectangle((72 * s, 58 * s, 84 * s, 132 * s), fill=255)
    draw.rectangle((136 * s, 44 * s, 148 * s, 118 * s), fill=255)
    draw.polygon([(72 * s, 56 * s), (148 * s, 40 * s), (148 * s, 64 * s), (72 * s, 80 * s)], fill=255)


def liked(draw):
    s, r, x, y, tip = SCALE, 30, 70, 76, 150
    far = math.hypot(96 - x, tip - y)
    turn = math.atan2(tip - y, 96 - x) + math.acos(r / far)
    side = x + r * math.cos(turn), y + r * math.sin(turn)
    for cx in (x, 192 - x):
        draw.ellipse(((cx - r) * s, (y - r) * s, (cx + r) * s, (y + r) * s), fill=255)
    draw.polygon([(side[0] * s, side[1] * s), (96 * s, (y - 14) * s), ((192 - side[0]) * s, side[1] * s), (96 * s, tip * s)],
                 fill=255)


ICONS = (("queue", queue, ((58, 20, 110), (150, 40, 160), (238, 72, 150))),
         ("songs", songs, ((120, 26, 130), (226, 56, 132), (255, 142, 62))),
         ("liked", liked, ((186, 24, 96), (246, 66, 110), (255, 120, 92))))


def main():
    text, tiles = ["// Made by art/make_row_icons.py. Do not edit.\n"], []
    for name, paint, colors in ICONS:
        glyph = Image.new("L", (BIG, BIG), 0)
        paint(ImageDraw.Draw(glyph))
        tile = lava(*colors)
        tile.paste((255, 255, 255), (0, 0), glyph)
        tile = tile.resize((SIZE, SIZE), Image.LANCZOS)
        data = io.BytesIO()
        tile.save(data, "JPEG", quality=90, subsampling=0)
        data = data.getvalue()
        text.append(f"static const uint8_t ICON_{name.upper()}[{len(data)}] = {{\n")
        for i in range(0, len(data), 24):
            text.append("    " + ",".join(str(b) for b in data[i:i + 24]) + ",\n")
        text.append("};\n")
        tiles.append(tile)
        print(name, len(data), "bytes")
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(text))
    if len(sys.argv) > 1:
        sheet = Image.new("RGB", (3 * 212 + 20, 300), (4, 22, 78))
        for i, tile in enumerate(tiles):
            sheet.paste(tile, (20 + i * 212, 14))
            sheet.paste(tile.resize((64, 64), Image.LANCZOS), (20 + i * 212, 222))
        sheet.save(sys.argv[1])


if __name__ == "__main__":
    main()
