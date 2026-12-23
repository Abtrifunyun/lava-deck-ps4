"""The Lava Deck wordmark for the quick menu's music panel, 208 x 80 (shown at 104 x 40), and as bytes for the plugin."""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROMFS = os.path.join(HERE, "..", "data")
HEADER = os.path.join(HERE, "..", "third_party", "shell-companion", "ps4", "mcw", "logo.h")
SCALE = 4
WIDTH, HEIGHT = 208, 80
STROKE = 3


def main(out):
    canvas = Image.new("RGBA", (WIDTH * SCALE, HEIGHT * SCALE), (255, 255, 255, 0))
    icon = Image.open(os.path.join(ROMFS, "ps4", "romfs", "sce_sys", "icon0.png")).convert("RGBA")
    n = icon.width
    crop = icon.crop((int(n * 0.07), int(n * 0.07), int(n * 0.93), int(n * 0.93)))
    side = 60 * SCALE
    disc = crop.resize((side, side), Image.LANCZOS)
    mask = Image.new("L", (side * 2, side * 2), 0)
    ImageDraw.Draw(mask).ellipse((2, 2, side * 2 - 3, side * 2 - 3), fill=255)
    canvas.paste(disc, (0, (HEIGHT * SCALE - side) // 2), mask.resize((side, side), Image.LANCZOS))

    font_file = os.path.join(ROMFS, "common", "romfs", "skin", "font.ttf")
    left_edge, room = 68 * SCALE, (WIDTH - 68 - 2) * SCALE
    size = 60 * SCALE
    while True:
        font = ImageFont.truetype(font_file, size)
        box = font.getbbox("Lava Deck", stroke_width=STROKE)
        if box[2] - box[0] <= room:
            break
        size -= 1
    text = Image.new("RGBA", canvas.size, (255, 255, 255, 0))
    y = (HEIGHT * SCALE - (box[3] - box[1])) // 2 - box[1]
    ImageDraw.Draw(text).text((left_edge - box[0], y), "Lava Deck", font=font, fill=(255, 255, 255, 255),
                              stroke_width=STROKE, stroke_fill=(255, 255, 255, 255))
    canvas.alpha_composite(text)
    canvas.resize((WIDTH, HEIGHT), Image.LANCZOS).save(out)
    print("wrote", os.path.normpath(out))
    with open(out, "rb") as f:
        data = f.read()
    with open(HEADER, "w", encoding="utf-8", newline="\n") as f:
        f.write(f"// Made by art/make_quick_menu_logo.py. Do not edit.\nstatic const uint8_t LOGO[{len(data)}] = {{\n")
        for i in range(0, len(data), 24):
            f.write("    " + ",".join(str(b) for b in data[i:i + 24]) + ",\n")
        f.write("};\n")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "quick-menu-logo.png"))
