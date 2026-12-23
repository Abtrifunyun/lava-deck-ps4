import os

from PIL import Image, ImageDraw

SIZE = 36
SCALE = 8
OUT = 72
HERE = os.path.dirname(os.path.abspath(__file__))
SKIN = os.path.join(HERE, "..", "data", "common", "romfs", "skin")


def save(name, paint):
    big = SIZE * SCALE
    mask = Image.new("L", (big, big), 0)
    paint(ImageDraw.Draw(mask), SCALE)
    icon = Image.new("RGBA", (OUT, OUT), (255, 255, 255, 0))
    icon.putalpha(mask.resize((OUT, OUT), Image.LANCZOS))
    icon.save(os.path.join(SKIN, name))
    print("wrote", name)


def folder(draw, s):
    draw.rounded_rectangle((3 * s, 6 * s, 16 * s, 14 * s), radius=2 * s, fill=255)
    draw.rounded_rectangle((3 * s, 10 * s, 33 * s, 30 * s), radius=2 * s, fill=255)


def artist(draw, s):
    draw.ellipse((12 * s, 5 * s, 24 * s, 17 * s), fill=255)
    draw.pieslice((5 * s, 20 * s, 31 * s, 46 * s), 180, 360, fill=255)


def album(draw, s):
    draw.ellipse((3 * s, 3 * s, 33 * s, 33 * s), fill=255)
    draw.ellipse((13 * s, 13 * s, 23 * s, 23 * s), fill=0)
    draw.ellipse((16 * s, 16 * s, 20 * s, 20 * s), fill=255)


def heart(draw, s):
    draw.ellipse((3 * s, 5 * s, 19 * s, 21 * s), fill=255)
    draw.ellipse((17 * s, 5 * s, 33 * s, 21 * s), fill=255)
    draw.polygon([(5 * s, 18.2 * s), (18 * s, 11 * s), (31 * s, 18.2 * s), (18 * s, 32 * s)], fill=255)


def heart_shape(draw, s, grow, fill):
    c, d = 18 * s, 15.5 * s

    def at(x, y):
        return c + (x * s - c) * grow, d + (y * s - d) * grow

    for left, right in ((3, 19), (17, 33)):
        draw.ellipse((*at(left, 5), *at(right, 21)), fill=fill)
    draw.polygon([at(5, 18.2), at(18, 11), at(31, 18.2), at(18, 32)], fill=fill)


def heart_line(draw, s):
    heart_shape(draw, s, 1, 255)
    heart_shape(draw, s, 0.74, 0)


def shuffle(draw, s):
    for points in (((3, 10), (10, 10), (23, 26), (28, 26)), ((3, 26), (10, 26), (14, 21)), ((19, 15), (23, 10), (28, 10))):
        draw.line([(x * s, y * s) for x, y in points], fill=255, width=int(3.4 * s), joint="curve")
    for y in (10, 26):
        draw.polygon([(27 * s, (y - 6) * s), (34 * s, y * s), (27 * s, (y + 6) * s)], fill=255)


def next_song(draw, s):
    draw.polygon([(6 * s, 6 * s), (24 * s, 18 * s), (6 * s, 30 * s)], fill=255)
    draw.rectangle((25 * s, 6 * s, 30 * s, 30 * s), fill=255)


def previous_song(draw, s):
    draw.polygon([(30 * s, 6 * s), (12 * s, 18 * s), (30 * s, 30 * s)], fill=255)
    draw.rectangle((6 * s, 6 * s, 11 * s, 30 * s), fill=255)


def minus(draw, s):
    draw.rounded_rectangle((6 * s, 15.5 * s, 30 * s, 20.5 * s), radius=2 * s, fill=255)


def plus(draw, s):
    minus(draw, s)
    draw.rounded_rectangle((15.5 * s, 6 * s, 20.5 * s, 30 * s), radius=2 * s, fill=255)


def themes(draw, s):
    draw.ellipse((3 * s, 4 * s, 33 * s, 32 * s), fill=255)
    draw.ellipse((20 * s, 20 * s, 38 * s, 36 * s), fill=0)
    for x, y in ((10.5, 19), (13, 11.5), (21, 9.5), (27.5, 14)):
        draw.ellipse(((x - 2.6) * s, (y - 2.6) * s, (x + 2.6) * s, (y + 2.6) * s), fill=0)


def search(draw, s):
    draw.ellipse((4 * s, 4 * s, 25 * s, 25 * s), fill=255)
    draw.ellipse((8.2 * s, 8.2 * s, 20.8 * s, 20.8 * s), fill=0)
    draw.line([(22 * s, 22 * s), (30.5 * s, 30.5 * s)], fill=255, width=int(5 * s))
    draw.ellipse((28.2 * s, 28.2 * s, 32.8 * s, 32.8 * s), fill=255)


def playlist(draw, s):
    for y, left in ((7, 4), (15, 4), (23, 18)):
        draw.rounded_rectangle((left * s, y * s, 32 * s, (y + 4) * s), radius=2 * s, fill=255)
    draw.polygon([(4 * s, 20 * s), (4 * s, 32 * s), (14 * s, 26 * s)], fill=255)


def main():
    save("folder.png", folder)
    save("artist.png", artist)
    save("album.png", album)
    save("heart.png", heart)
    save("themes.png", themes)
    save("heart_line.png", heart_line)
    save("shuffle.png", shuffle)
    save("next.png", next_song)
    save("previous.png", previous_song)
    save("minus.png", minus)
    save("plus.png", plus)
    save("search.png", search)
    save("playlist.png", playlist)


if __name__ == "__main__":
    main()
