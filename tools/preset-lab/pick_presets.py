import csv
import glob
import os
import re
import shutil
import sys

LAB = "C:/PS4Dev/milkdrop/lab"
PACK = "C:/PS4Dev/milkdrop/presets/presets-cream-of-the-crop/"


def rows(pattern):
    out = []
    for path in sorted(glob.glob(pattern)):
        for r in csv.DictReader(open(path, encoding="utf-8", errors="replace")):
            try:
                for k in ("load_ms", "first_ms", "cpu_ms", "frame_ms", "luma", "dark", "bright", "motion", "detail", "color", "react"):
                    r[k] = float(r[k])
            except (TypeError, ValueError):
                continue
            r["file"] = os.path.basename(path)
            out.append(r)
    return out


def good(r, cpu):
    return (r["ok"] == "1" and r["glerr"] == "0" and r["cpu_ms"] < cpu and 14 < r["luma"] < 165
            and r["dark"] < 0.72 and r["bright"] < 0.22 and 1.5 < r["motion"] < 42 and 1.2 < r["detail"] < 22
            and r["color"] > 14)


def score(r):
    balance = 1 - abs(r["luma"] - 75) / 90
    return (min(r["color"], 90) / 90 * 1.2 + balance + min(r["motion"], 18) / 18 * 0.7
            + min(r["detail"], 9) / 9 * 0.8 + max(0, r["react"]) * 0.9 - r["cpu_ms"] * 0.25 - r["dark"] * 0.5)


def category(path):
    return path[len(PACK):].split("/")[0] if path.startswith(PACK) else "?"


def nice_name(path):
    name = os.path.splitext(os.path.basename(path))[0]
    name = re.sub(r"[_]+", " ", name)
    name = name.encode("ascii", "ignore").decode()
    return re.sub(r"\s+", " ", name).replace("|", "/").strip(" -")


def export(paths, out):
    folder = os.path.join(out, "presets")
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    with open(os.path.join(folder, "index.txt"), "w", encoding="utf-8", newline="\n") as index:
        for i, path in enumerate(paths):
            file = f"{i:04d}.milk"
            shutil.copyfile(path, os.path.join(folder, file))
            index.write(f"{file}|{nice_name(path)}\n")


if __name__ == "__main__":
    allrows = rows(sys.argv[1])
    cpu = float(sys.argv[2])
    per = int(sys.argv[3])
    picked = []
    byc = {}
    for r in allrows:
        if good(r, cpu):
            byc.setdefault(category(r["path"]), []).append(r)
    for c, items in sorted(byc.items()):
        items.sort(key=score, reverse=True)
        picked += items[:per]
        print(f"{c}: {len(items)} good of {sum(category(r['path']) == c for r in allrows)}, taking {min(per, len(items))}")
    if len(sys.argv) > 4:
        with open(sys.argv[4], "w", encoding="utf-8", newline="\n") as f:
            f.write("".join(r["path"] + "\n" for r in picked))
    if len(sys.argv) > 5:
        export([r["path"] for r in picked], sys.argv[5])
    print(len(allrows), "auditioned,", len(picked), "picked")
