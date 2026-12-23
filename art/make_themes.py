import os

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
APP = os.path.join(HERE, "..", "data", "common", "romfs", "themes")
ICON = 176
BLOBS = [(0.30, 0.24, 0.150), (0.68, 0.36, 0.115), (0.44, 0.60, 0.170), (0.80, 0.72, 0.085), (0.20, 0.80, 0.075),
         (0.50, 1.06, 0.280)]

FREE = {
    "violet": dict(name="Violet", about="Drift slowly through a violet nebula. Clouds of smoke open up and slide past you, lit from behind by a far-off glow, while stars stream by at different depths. The calm one, and the look Lava Deck started with.",
                   accent="#aa6eff", motion="smoke", color1="#b27aff", color2="#5a2ea8", strength=88),
    "lava-lamp": dict(name="Lava Lamp", about="A lava lamp that really flows. Wax heats up in the pool at the bottom, swells into plumes and teardrops that break away and rise, then cools, slumps and sinks back to melt into the pool again.",
                      background="#130b1d", panel="#20142f", tile="#3a2852", text="#f4ecf8", soft="#d8cbe2",
                      dim="#ab9bbb", accent="#ff6cae", motion="lava", color1="#ff5aa0", color2="#ff9a3a", strength=88),
    "midnight": dict(name="Midnight", about="A city at night through a rain-streaked window. Beads of water cling to the glass and slide down in fits and starts, bending the blurred street lights behind them.",
                     background="#0a101c", panel="#121b2d", tile="#203049", text="#e8eef8", soft="#bccadf",
                     dim="#8395b0", accent="#5ab4ff", motion="rain", color1="#ffb45a", color2="#5ab4ff", strength=90),
}


def rgb(text):
    return np.array([int(text[i:i + 2], 16) for i in (1, 3, 5)], dtype=float)


def draw_icon(theme, file):
    y, x = np.mgrid[0:ICON, 0:ICON] / (ICON - 1)
    field = np.zeros((ICON, ICON))
    for bx, by, radius in BLOBS:
        field += (radius ** 2 / ((x - bx) ** 2 + (y - by) ** 2 + 1e-4)) ** 2
    mask = np.clip((field - 0.94) / 0.12, 0, 1)
    glow = np.clip(field, 0, 1) * 0.35
    accent = theme.get("accent", "#aa6eff")
    top, bottom = rgb(theme.get("color1", accent)), rgb(theme.get("color2", accent))
    lava = top * (1 - y[..., None]) + bottom * y[..., None]
    back = rgb(theme.get("background", "#121216"))
    amount = np.maximum(mask, glow)[..., None] if "motion" in theme else mask[..., None] * 0.85
    picture = back * (1 - amount) + lava * amount
    Image.fromarray(np.clip(picture, 0, 255).astype(np.uint8), "RGB").save(file)


def write(folder, themes, locked=False):
    for key, theme in themes.items():
        target = os.path.join(folder, key)
        os.makedirs(target, exist_ok=True)
        shown = dict(theme)
        if locked:
            shown["supporter"] = 1
        with open(os.path.join(target, "theme.txt"), "w", encoding="utf-8", newline="\n") as f:
            f.writelines(f"{k}={v}\n" for k, v in shown.items())
        draw_icon(theme, os.path.join(target, "icon.png"))
        print("wrote", os.path.normpath(target))


def pictures(stage, themes, folders):
    for key, theme in themes.items():
        shot = Image.open(os.path.join(stage, "t_" + key + ".ppm"))
        bare = Image.open(os.path.join(stage, "b_" + key + ".ppm"))
        side = bare.height - 60
        left = bare.width - side if theme.get("motion") == "vinyl" else (bare.width - side) // 2
        icon = bare.crop((left, 0, left + side, side)).resize((ICON, ICON), Image.LANCZOS)
        drawn = theme.get("motion", "lava") == "lava"
        for folder in folders:
            target = os.path.join(folder, key)
            if os.path.isdir(target):
                shot.resize((960, 540), Image.LANCZOS).save(os.path.join(target, "preview.jpg"), quality=90)
                if not drawn:
                    icon.save(os.path.join(target, "icon.png"))
        print("pictures for", key)


if __name__ == "__main__":
    write(APP, FREE)
