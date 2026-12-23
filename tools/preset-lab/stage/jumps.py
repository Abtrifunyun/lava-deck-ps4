import subprocess
import sys

import numpy as np

for path in sys.argv[1:]:
    w, h = 480, 272
    raw = subprocess.run(['ffmpeg', '-loglevel', 'error', '-i', path, '-vf', f'scale={w}:{h}', '-f', 'rawvideo', '-pix_fmt', 'gray', '-'],
                         capture_output=True).stdout
    frames = np.frombuffer(raw, np.uint8).reshape(-1, h, w).astype(np.float32)
    d = np.abs(np.diff(frames, axis=0))
    blocks = d.reshape(d.shape[0], h // 16, 16, w // 16, 16).mean(axis=(2, 4))
    peak = blocks.max(axis=(1, 2))
    accel = np.abs(np.diff(peak))
    med = np.median(peak)
    worst = np.argsort(peak)[::-1][:5]
    print(f'{path.split("/")[-1]}: {len(frames)} frames, typical biggest local change {med:.2f}, worst {peak.max():.2f}, '
          f'frames over 2x typical: {int((peak > med * 2).sum())}, over 3x: {int((peak > med * 3).sum())}, '
          f'biggest jump in change {accel.max():.2f}')
    for i in worst:
        y, x = np.unravel_index(blocks[i].argmax(), blocks[i].shape)
        print(f'   frame {i} -> {i + 1}: {peak[i]:.2f} at {x * 16 * 4} {y * 16 * 4}')
