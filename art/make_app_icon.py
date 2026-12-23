import os

import numpy as np
from PIL import Image, ImageDraw, ImageFont

SIZE = 512
SCALE = 3
N = SIZE * SCALE
HERE = os.path.dirname(os.path.abspath(__file__))
ROMFS = os.path.join(HERE, "..", "data")
BLOBS = [(0.50, 0.50, 0.105), (0.36, 0.30, 0.062), (0.60, 0.25, 0.072), (0.62, 0.335, 0.040), (0.285, 0.50, 0.045),
         (0.705, 0.54, 0.058), (0.39, 0.745, 0.082), (0.50, 0.775, 0.060), (0.645, 0.725, 0.050), (0.27, 0.63, 0.026),
         (0.465, 0.175, 0.026), (0.745, 0.385, 0.028), (0.465, 0.345, 0.030)]


def mix(a, b, t):
    return np.array(a)[None, None, :] * (1 - t)[..., None] + np.array(b)[None, None, :] * t[..., None]


def blend(image, color, mask):
    return image * (1 - mask[..., None]) + color * mask[..., None]


def main():
    y, x = np.mgrid[0:N, 0:N] / (N - 1)
    image = mix((20, 16, 30), (66, 30, 92), y)
    distance = np.hypot(x - 0.5, y - 0.5)
    disc = np.clip((0.43 - distance) * N / 2, 0, 1)
    grooves = 18 + 9 * (np.sin(distance * 250) > 0.82)
    image = blend(image, np.stack([grooves, grooves * 0.92, grooves * 1.2], axis=-1), disc)

    field = np.zeros((N, N))
    for bx, by, radius in BLOBS:
        field += (radius ** 2 / ((x - bx) ** 2 + (y - by) ** 2 + 1e-6)) ** 1.7
    inside = np.clip((0.40 - distance) * N / 2, 0, 1)
    lava = np.clip((field - 1.0) * 18, 0, 1) * inside
    glow = np.clip(field, 0, 1) * 0.5 * inside
    t = np.clip((y - 0.14) / 0.72, 0, 1)
    color = np.where((t < 0.5)[..., None], mix((165, 100, 255), (255, 70, 150), np.clip(t * 2, 0, 1)),
                     mix((255, 70, 150), (255, 176, 64), np.clip(t * 2 - 1, 0, 1)))
    image = blend(image, color, glow)
    light = np.clip((field - 1.4) / 9, 0, 1) * 0.32
    image = blend(image, color * (1 - light[..., None]) + 255 * light[..., None], lava)

    picture = Image.fromarray(np.clip(image, 0, 255).astype(np.uint8), "RGB")
    draw = ImageDraw.Draw(picture)
    c, r = N / 2, N * 0.052
    draw.polygon([(c - r * 0.62, c - r), (c - r * 0.62, c + r), (c + r, c)], fill=(255, 255, 255))
    picture = picture.resize((SIZE, SIZE), Image.LANCZOS)
    for out in (os.path.join(ROMFS, "ps4", "romfs", "sce_sys", "icon0.png"),
                os.path.join(ROMFS, "common", "romfs", "skin", "app.png")):
        picture.save(out)
        print("wrote", os.path.normpath(out))
    draw = ImageDraw.Draw(picture)
    font = ImageFont.truetype(os.path.join(ROMFS, "common", "romfs", "skin", "font.ttf"), 76)
    left, top, right, bottom = draw.textbbox((0, 0), "PRO", font=font)
    width, height = right - left + 44, bottom - top + 34
    x, y = SIZE - width - 26, SIZE - height - 26
    draw.rounded_rectangle((x, y, x + width, y + height), radius=18, fill=(18, 14, 26), outline=(255, 176, 64), width=5)
    draw.text((x + 22 - left, y + 17 - top), "PRO", font=font, fill=(255, 255, 255))
    out = os.path.join(HERE, "icon0-pro.png")
    picture.save(out)
    print("wrote", os.path.normpath(out))


if __name__ == "__main__":
    main()
