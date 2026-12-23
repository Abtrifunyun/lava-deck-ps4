import math
import os
import struct
import subprocess
import tempfile

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
BGM = os.path.join(HERE, '..', '..', 'third_party', 'shell-companion', 'ps4', 'bgm')
FOLDER = tempfile.mkdtemp(prefix='dsptest')
EXE = os.path.join(FOLDER, 'dsp_test.exe')
problems = []

HARNESS = r'''
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "dsp.h"
int main(int argc, char** argv){
    int preset=atoi(argv[1]), lev=atoi(argv[2]);
    FILE* in=fopen(argv[3],"rb"); FILE* out=fopen(argv[4],"wb");
    dspSet(preset, lev); dspReset(); dspSet(preset, lev);
    if(argc>5) dspVolume(atof(argv[5]));
    static int16_t buf[1024*2]; static float wide[1024*2];
    int n;
    if(argc>6) while((n=fread(wide,8,1024,in))>0){ dspProcessFloat(wide,n); fwrite(wide,8,n,out); }
    else while((n=fread(buf,4,1024,in))>0){ dspProcess(buf,n); fwrite(buf,4,n,out); }
    fclose(in); fclose(out); return 0;
}
'''


def build():
    src = os.path.join(FOLDER, 'harness.c')
    open(src, 'w').write(HARNESS)
    r = subprocess.run(['gcc', '-O2', '-Wall', '-Wextra', '-I', BGM, src, os.path.join(BGM, 'dsp.c'), '-o', EXE, '-lm'],
                       capture_output=True, text=True)
    if r.returncode:
        raise SystemExit(r.stderr)


def run(preset, lev, pcm):
    fin = os.path.join(FOLDER, 'in.raw'); fout = os.path.join(FOLDER, 'out.raw')
    pcm.astype('<i2').tofile(fin)
    subprocess.run([EXE, str(preset), str(lev), fin, fout], check=True)
    return np.fromfile(fout, dtype='<i2').astype(float)


def run_wide(preset, lev, sound, volume=1):
    fin = os.path.join(FOLDER, 'in.f32'); fout = os.path.join(FOLDER, 'out.f32')
    (sound / 32768).astype('<f4').tofile(fin)
    subprocess.run([EXE, str(preset), str(lev), fin, fout, str(volume), 'wide'], check=True)
    return np.fromfile(fout, dtype='<f4').astype(float) * 32768


def tone(hz, seconds, amp):
    t = np.arange(int(48000 * seconds))
    s = (amp * np.sin(2 * math.pi * hz * t / 48000)).astype(float)
    return np.repeat(s, 2)  # stereo interleave (same both)


def level_db(out, hz):
    part = out[::2][48000:]  # left, skip first second (filter settle)
    if len(part) < 4800:
        return -99
    t = np.arange(len(part)) * 2 * math.pi * hz / 48000
    a = (np.sin(t) @ part) * 2 / len(part)
    b = (np.cos(t) @ part) * 2 / len(part)
    return 20 * math.log10(max(math.hypot(a, b), 1e-9) / 32768)


def expect(what, ok, detail=''):
    print(('ok  ' if ok else 'BAD ') + what, detail)
    if not ok:
        problems.append(what)


def main():
    build()
    # EQ: bass boost (preset 1) should lift 60 Hz and leave 3 kHz ~unchanged vs flat
    for preset, name in ((1, 'bass'), (2, 'treble')):
        for hz in (60, 1000, 14000):
            flat = level_db(run(0, 0, tone(hz, 3, 8000)), hz)
            eqd = level_db(run(preset, 0, tone(hz, 3, 8000)), hz)
            d = eqd - flat
            if name == 'bass':
                want = d > 3 if hz == 60 else abs(d) < 1.5
            else:
                want = d > 3 if hz == 14000 else (abs(d) < 1.5 if hz == 1000 else True)
            expect('%s preset at %d Hz' % (name, hz), want, '%+.1f dB' % d)
    # Flat preset, EQ off = identity (no clipping, same level)
    for hz in (100, 1000, 10000):
        d = level_db(run(0, 0, tone(hz, 2, 10000)), hz) - 20 * math.log10(10000 / 32768)
        expect('flat is clean at %d Hz' % hz, abs(d) < 0.3, '%+.2f dB' % d)
    # Leveling: a quiet tone is raised toward target, a loud tone is held below clipping
    quiet = run(0, 1, tone(1000, 12, 1500))
    loud = run(0, 1, tone(1000, 12, 26000))
    q_end = np.abs(quiet[::2][-48000:]).max()
    l_end = np.abs(loud[::2][-48000:]).max()
    expect('leveling raises a quiet track', q_end > 2600, 'peak %d' % q_end)
    expect('leveling does not quiet a loud track', l_end >= 24000 and l_end <= 32767,
           'peak %d (input 26000)' % l_end)
    # Quiet intro then a loud drop: the boost must back off fast, not clip for long
    import numpy as _np
    intro = _np.concatenate([tone(1000, 5, 2000), tone(1000, 5, 28000)])
    out = run(0, 1, intro)
    loud_part = out[::2][int(6.0 * 48000):]  # 1 s after the drop onward
    clip_frac = float((_np.abs(loud_part) >= 32767).mean())
    expect('loud drop after quiet intro does not stay clipped', clip_frac < 0.02, '%.2f%% clipped' % (100 * clip_frac))
    # The limiter: nothing past full scale, and sound that needs none is untouched
    late = 2 * 239
    noise = np.random.default_rng(1).integers(-32768, 32768, 2 * 48000 * 2)
    same = run(0, 0, noise)
    expect('sound that needs nothing comes out bit for bit, 5 ms late', np.array_equal(same[late:], noise[:-late]))
    peaks = tone(60, 6, 30000) + tone(3000, 6, 4000) * (np.arange(6 * 48000 * 2) % 48000 < 9000)
    wide = run_wide(1, 1, peaks)
    expect('no peak passes full scale', np.abs(wide).max() <= 32768.01, 'highest %.1f' % np.abs(wide).max())
    out = run(1, 1, peaks)
    flat_top = np.abs(out) >= 32767
    longest = max((len(r) for r in ''.join('x' if v else ' ' for v in flat_top[::2]).split()), default=0)
    expect('peaks are eased down, not cut flat', longest <= 4, '%d samples in a row at the top' % longest)
    jumps = np.abs(np.diff(run_wide(0, 1, np.concatenate([tone(200, 3, 3000), tone(200, 3, 32000)]))[::2])).max()
    expect('no click as the limiter starts', jumps < 32768 * 2 * math.pi * 200 / 48000 * 2.2, 'step %.0f' % jumps)
    # The app's float sound and the plugin's 16-bit sound: one result
    music = (tone(80, 8, 14000) + tone(900, 8, 9000)) * (0.2 + 0.8 * (np.arange(8 * 48000 * 2) > 4 * 48000 * 2))
    music = np.round(music)
    near = np.abs(run_wide(1, 1, music) - run(1, 1, music)).max()
    expect('app and home screen give the same sound', near <= 2, 'at most %.2f of 32768 apart' % near)
    half = run_wide(1, 1, music, 0.5)
    expect('volume is applied last', np.abs(half[96000:] * 2 - run_wide(1, 1, music)[96000:]).max() < 1)
    # No NaN/huge values anywhere
    allv = np.concatenate([run(p, 1, tone(500, 2, 20000)) for p in range(6)])
    expect('no clipping blowups across presets', np.abs(allv).max() <= 32767, 'max %d' % np.abs(allv).max())
    print('ALL FINE' if not problems else 'PROBLEMS: ' + ', '.join(problems))


main()
