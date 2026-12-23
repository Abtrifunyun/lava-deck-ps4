import subprocess
import sys

import numpy as np

for path in sys.argv[1:]:
    w, h = 320, 180
    raw = subprocess.run(['ffmpeg', '-loglevel', 'error', '-i', path, '-vf', f'fps=2,scale={w}:{h}', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'],
                         capture_output=True).stdout
    frames = np.frombuffer(raw, np.uint8).reshape(-1, h, w, 3).astype(np.int16)
    tops = []
    for f in frames:
        wax = (f[..., 0] > 150) & (f[..., 0] - f[..., 2] > 40)
        rows = np.where(wax[:, 20:-20].any(1))[0]
        tops.append(1 - rows.min() / h if len(rows) else 0)
    tops = np.array(tops)
    print(f'{path.split("/")[-1]}: {len(tops)} samples, highest wax: median {np.median(tops):.2f}, max {tops.max():.2f}, '
          f'time above half {np.mean(tops > 0.5):.0%}, above 0.7 {np.mean(tops > 0.7):.0%}')
