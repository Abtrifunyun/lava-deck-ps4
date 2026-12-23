import os
import subprocess
import wave

import numpy as np

SR = 44100
INTERVAL = 1.2
COUNT = 200
BEEP = 0.11
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "data", "common", "romfs", "spin-sync.flac")


def main():
    total = int(round(INTERVAL * COUNT * SR))
    t = np.arange(total) / SR
    sound = np.zeros(total)
    for cycles, level in ((264, 0.010), (396, 0.007), (528, 0.005)):
        sound += level * np.sin(2 * np.pi * cycles / INTERVAL * t)
    n = int((BEEP + 0.04) * SR)
    b = np.arange(n) / SR
    shape = np.minimum(1, b / 0.0015) * np.where(b < BEEP, 1, np.maximum(0, 1 - (b - BEEP) / 0.04))
    beep = (np.sin(2 * np.pi * 1000 * b) + 0.45 * np.sin(2 * np.pi * 2000 * b)) * shape
    beep *= 0.72 / np.abs(beep).max()
    for i in range(1, COUNT):
        at = int(round(i * INTERVAL * SR))
        sound[at:at + n] += beep
    pcm = (np.stack([sound, sound], axis=1) * 32767).round().astype("<i2")
    wav = OUT + ".wav"
    with wave.open(wav, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", wav, "-compression_level", "8",
                    "-metadata", "title=Sync beeps", OUT], check=True)
    os.remove(wav)
    print("wrote", os.path.normpath(OUT), total / SR, "s", os.path.getsize(OUT), "bytes")


if __name__ == "__main__":
    main()
