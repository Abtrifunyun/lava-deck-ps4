import concurrent.futures
import math
import os
import re
import shutil
import subprocess
import sys
import tempfile

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
BGM = os.path.join(HERE, '..', '..', 'third_party', 'shell-companion', 'ps4', 'bgm')
FOLDER = tempfile.mkdtemp(prefix='playertest')
MUSIC = os.path.join(FOLDER, 'music')
EXE = os.path.join(FOLDER, 'player_test.exe')
problems = []


def run(args):
    return subprocess.run(args, capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=100)


def build():
    done = run(['gcc', '-O2', '-w', '-DSC_COMPANION', '-fsanitize=undefined', '-fsanitize-trap=undefined',
                '-fno-sanitize=alignment', os.path.join(HERE, 'player_test.c'), os.path.join(BGM, 'bgm.c'),
                os.path.join(BGM, 'mp3.c'), os.path.join(BGM, 'flac.c'), os.path.join(BGM, 'dsp.c'), '-o', EXE])
    if done.returncode:
        sys.exit(done.stderr)


def sweep(name, start, rate, *how, seconds=60):
    wave = 'aevalsrc=\'0.5*sin(2*PI*(%d*t+5*t*t))|0.5*sin(2*PI*(%d*t+5*t*t))\':d=%d:s=%d' % (start, start, seconds, rate)
    done = run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'lavfi', '-i', wave, '-metadata', 'title=' + name, *how,
                os.path.join(MUSIC, name)])
    assert not done.returncode, done.stderr


def shell(name, queue, script, off=True):
    root = os.path.join(FOLDER, name)
    home = os.path.join(root, 'user', 'data', 'ShellCompanion', 'ps4')
    os.makedirs(home)
    subprocess.run(['cmd', '/c', 'mklink', '/J', os.path.join(root, 'user', 'data', 'Music'), MUSIC],
                   capture_output=True)
    if off:
        open(os.path.join(home, 'mcw.off'), 'w').close()
    with open(os.path.join(home, 'queue.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(queue)
    raw = os.path.join(root, 'sound.raw')
    done = run([EXE, root, raw, *[str(x) for x in script]])
    sound = np.fromfile(raw, dtype=np.int16).reshape(-1, 2)
    status = open(os.path.join(home, 'status.txt'), encoding='utf-8').read()
    return done, sound, dict(line.split('=', 1) for line in status.splitlines() if '=' in line)


def pitch(sound, at, seconds=0.2):
    part = sound[int(at * 48000):int((at + seconds) * 48000), 0].astype(float)
    if len(part) < 4000 or np.abs(part).max() < 200:
        return 0.0
    size = 1 << 18
    spectrum = np.abs(np.fft.rfft(part * np.hanning(len(part)), size))
    return float(np.argmax(spectrum)) * 48000 / size


def expect(what, good, detail=''):
    print('ok ' if good else 'BAD', what, detail)
    if not good:
        problems.append(what)


def line(name, title=None, artist='A', album='B'):
    text = '/user/data/Music/' + name
    return text + ('\t%s\t%s\t%s\n' % (title, artist, album) if title else '\n')


SONGS = [('a.mp3', 400, 44100), ('b.flac', 2000, 44100), ('c.flac', 4000, 48000), ('d.wav', 6000, 44100),
         ('e.flac', 8000, 96000), ('f.mp3', 10000, 48000)]


def handoffs():
    queue = ''.join(line(name, 'Song ' + name) for name, _, _ in SONGS)
    for at, (name, start, _) in enumerate(SONGS):
        done, sound, status = shell('hand%d' % at, '#start %d\n#position 41500\n' % at + queue,
                                    [2000, 'volume=20000;repeat=1;shuffle=0;reload;play', 7000, 'takeback', 8000, 'quit'])
        first = re.search(r'\[ *([\d.]+)\] FIRST SOUND ([\d.]+) ms', done.stdout)
        if done.returncode or not first:
            expect('hand over ' + name, False, 'exit %d\n%s' % (done.returncode, done.stdout[-1500:]))
            continue
        begin, work = float(first.group(1)), float(first.group(2))
        place = (pitch(sound, begin + 0.1) - start) / 10 - 0.2
        expect('hand over ' + name, abs(place - 41.5) < 0.12 and work < 400,
               'starts at %.2f s (wanted 41.50), %.0f ms of work' % (place, work))
        back = int(status['pos_ms']) / 1000
        expect('take back ' + name, status['state'] == 'stopped' and int(status['track']) == at and
               abs(back - (41.5 + 7.0 - begin)) < 0.35, 'song %s at %.2f s' % (status['track'], back))
        expect('one pop-up for ' + name, done.stdout.count('TOAST') == 1)


def order():
    queue = '#start 5\n#position 57000\n' + ''.join(line(name, 'Song ' + name) for name, _, _ in SONGS)
    done, sound, status = shell('order', queue, [1000, 'repeat=1;reload;play', 7000, 'next', 9000, 'next', 11000, 'next',
                                                 12000, 'prev', 13000, 'pause', 15000, 'play', 17000, 'quit'])
    heard = [pitch(sound, t) for t in (2.0, 5.5, 8.0, 10.0, 11.7, 12.7, 14.0, 16.0)]
    lows = [10000, 400, 2000, 4000, 6000, 4000, 0, 4000]
    good = all((h < 1 if low == 0 else low <= h <= low + 700) for h, low in zip(heard, lows))
    expect('end of the queue goes on to the first, next, previous, pause, play', good and done.returncode == 0,
           ' '.join('%.0f' % h for h in heard))
    expect('one pop-up in all', done.stdout.count('TOAST') == 1)


def gaps():
    for name, rate in (('short1.flac', 44100), ('short2.mp3', 44100)):
        sweep(name, 500, rate, seconds=4)
    done, sound, _ = shell('gaps', '#start 0\n' + line('short1.flac', 'x') + line('short2.mp3', 'y'),
                           [1000, 'repeat=1;reload;play', 14000, 'quit'])
    loud = np.abs(sound[int(1.3 * 48000):int(13.5 * 48000), 0].astype(int)) > 300
    longest = run_length = 0
    for value in loud:
        run_length = 0 if value else run_length + 1
        longest = max(longest, run_length)
    expect('no long silence between songs', longest / 48 < 90, '%.0f ms at most' % (longest / 48))


def missing():
    queue = '#start 0\n' + line('gone.mp3', 'x') + line('junk.flac', 'y') + line('b.flac', 'z')
    with open(os.path.join(MUSIC, 'junk.flac'), 'wb') as f:
        f.write(b'fLaC' + bytes(range(256)) * 40)
    done, sound, status = shell('missing', queue, [1000, 'repeat=1;reload;play', 4000, 'takeback', 4500, 'quit'])
    expect('missing and broken files are skipped', done.returncode == 0 and int(status['track']) == 2 and
           2000 <= pitch(sound, 2.5) <= 2100)


def huge():
    many = ''.join(line(SONGS[i % 6][0], 'Title %d' % i, 'Artist %d' % (i % 500), 'Album %d' % (i % 900)) for i in range(9000))
    done, _, status = shell('huge', '#start 8001\n#position 30000\n' + many,
                            [1000, 'repeat=1;reload;play', 3000, 'takeback', 3500, 'quit'])
    work = float(re.search(r'FIRST SOUND ([\d.]+) ms', done.stdout).group(1))
    expect('9,000 songs handed over', work < 500 and int(status['track']) == 8001, '%.0f ms of work' % work)


def quality():
    tone = 'aevalsrc=\'0.7*sin(2*PI*%d*t)|0.7*sin(2*PI*%d*t)\':d=6:s=%d'
    for rate in (44100, 96000):
        for hertz in (1000, 10000, 16000, 19000):
            name = 'tone%d_%d.flac' % (rate, hertz)
            done = run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'lavfi', '-i', tone % (hertz, hertz, rate),
                        '-sample_fmt', 's16', os.path.join(MUSIC, name)])
            assert not done.returncode, done.stderr
            _, sound, _ = shell(name, '#start 0\n' + line(name, 'x'), [1000, 'reload;play', 5000, 'quit'])
            part = sound[int(2 * 48000):int(3 * 48000), 0].astype(float)
            t = np.arange(len(part)) * 2 * math.pi * hertz / 48000
            fit = np.stack([np.sin(t), np.cos(t)], axis=1)
            weights, *_ = np.linalg.lstsq(fit, part, rcond=None)
            level = 20 * math.log10(np.hypot(*weights) / (0.7 * 32767))
            noise = 20 * math.log10(np.std(part - fit @ weights) / (np.std(part) + 1e-9) + 1e-9)
            expect('%d Hz tone from %d Hz' % (hertz, rate), abs(level) < 0.6 and noise < -75,
                   'level %.2f dB, noise %.0f dB' % (level, noise))


def main():
    build()
    os.makedirs(MUSIC)
    pool = concurrent.futures.ThreadPoolExecutor(6)
    how = {'e.flac': ['-sample_fmt', 's32'], 'a.mp3': ['-b:a', '320k'], 'f.mp3': ['-q:a', '2']}
    list(pool.map(lambda song: sweep(song[0], song[1], song[2], *how.get(song[0], [])), SONGS))
    parts = [pool.submit(part) for part in (handoffs, order, gaps, missing, huge, quality)]
    for part in parts:
        part.result()
    for name in os.listdir(FOLDER):
        joined = os.path.join(FOLDER, name, 'user', 'data', 'Music')
        if os.path.isdir(joined):
            os.rmdir(joined)
    shutil.rmtree(FOLDER, ignore_errors=True)
    print('PROBLEMS: ' + ', '.join(problems) if problems else 'ALL FINE')


main()
