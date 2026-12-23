import argparse
import os
import subprocess
import sys
import threading
import time

EXE = "C:/PS4Dev/milkdrop/build/lab/preset_lab.exe"
HERE = os.path.dirname(os.path.abspath(__file__)).replace("\\", "/")
TEXTURES = HERE + "/../../data/common/romfs/milkdrop/textures"
AUDIO = "C:/PS4Dev/milkdrop/lab/demo.wav"
HEADER = "index,ok,load_ms,first_ms,cpu_ms,frame_ms,luma,dark,bright,motion,detail,color,react,glerr,message,path\n"


def last_index(path):
    last = -1
    if os.path.exists(path):
        with open(path, encoding="utf-8", errors="replace") as f:
            for line in f:
                head = line.split(",", 1)[0]
                if head.isdigit():
                    last = int(head)
    return last


def work(part, presets, out, shots, size, seconds, counts):
    list_file = f"{out}_{part}.txt"
    csv_file = f"{out}_{part}.csv"
    with open(list_file, "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(p + "\n" for p in presets))
    if last_index(csv_file) < 0:
        with open(csv_file, "w", encoding="utf-8", newline="\n") as f:
            f.write(HEADER)
    folder = "-"
    if shots:
        folder = f"{shots}/{part}"
        os.makedirs(folder, exist_ok=True)
    while True:
        start = last_index(csv_file) + 1
        counts[part] = start
        if start >= len(presets):
            return
        with open(f"{out}_{part}.log", "a") as log:
            run = subprocess.Popen([EXE, list_file, AUDIO, TEXTURES, csv_file, folder, *size, str(seconds),
                                    str(max(start, 0)) if start else "0"], stdout=log, stderr=log)
            seen, since, hung = start - 1, time.time(), False
            while run.poll() is None:
                time.sleep(2)
                now = last_index(csv_file)
                counts[part] = now + 1
                if now != seen:
                    seen, since = now, time.time()
                elif time.time() - since > 90:
                    run.kill()
                    hung = True
                    break
            run.wait()
        done = last_index(csv_file)
        if done + 1 < len(presets) and (hung or run.returncode != 0):
            bad = done + 1
            with open(csv_file, "a", encoding="utf-8", newline="\n") as f:
                f.write(f'{bad},0,0,0,0,0,0,0,0,0,0,0,0,0,{"hung" if hung else "crashed"},"{presets[bad]}"\n')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("list")
    parser.add_argument("out")
    parser.add_argument("--shots", default="")
    parser.add_argument("--size", default="640x360")
    parser.add_argument("--seconds", type=float, default=5)
    parser.add_argument("--parts", type=int, default=6)
    args = parser.parse_args()
    presets = [line.strip() for line in open(args.list, encoding="utf-8") if line.strip()]
    counts = [0] * args.parts
    threads = [threading.Thread(target=work, args=(i, presets[i::args.parts], args.out, args.shots, args.size.split("x"),
                                                   args.seconds, counts)) for i in range(args.parts)]
    begin = time.time()
    for t in threads:
        t.start()
    while any(t.is_alive() for t in threads):
        time.sleep(30)
        print(f"{sum(counts)} of {len(presets)} after {(time.time() - begin) / 60:.1f} min", flush=True)
    print(f"DONE {len(presets)} in {(time.time() - begin) / 60:.1f} min", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
