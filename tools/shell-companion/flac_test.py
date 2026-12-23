import array
import concurrent.futures
import os
import random
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, '..', '..', 'third_party', 'shell-companion', 'ps4', 'bgm', 'flac.c')


def run(args):
    return subprocess.run(args, capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=120)


def ffmpeg(*args):
    done = run(['ffmpeg', '-y', '-loglevel', 'error', *args])
    assert done.returncode == 0, done.stderr


def samples(path):
    data = array.array('h')
    with open(path, 'rb') as f:
        data.frombytes(f.read())
    return data


def main():
    folder = tempfile.mkdtemp(prefix='flactest')
    exe = os.path.join(folder, 'flac_test.exe')
    built = run(['gcc', '-O2', '-Wall', '-Wextra', '-fsanitize=undefined', '-fsanitize-trap=undefined',
                 os.path.join(HERE, 'flac_test.c'), SOURCE, '-o', exe])
    assert built.returncode == 0, built.stderr
    print(built.stderr.strip())
    sound = "aevalsrc='0.4*sin(2*PI*(300+40*t)*t)+0.2*sin(2*PI*2711*t)+0.1*random(0)|0.5*sin(2*PI*441*t)+0.15*random(1)':d=9:s="
    cases = []
    for rate in (44100, 48000, 96000, 22050):
        for kind in ('s16', 's32'):
            for level in (0, 5, 8, 12):
                cases.append((rate, kind, level, 2, []))
    cases += [(44100, 's16', 5, 1, []), (44100, 's32', 5, 1, []), (44100, 's16', 8, 6, []),
              (44100, 's16', 5, 2, ['-frame_size', '1152']), (48000, 's16', 5, 2, ['-frame_size', '65535']),
              (44100, 's16', 5, 2, ['-ch_mode', 'left_side']), (44100, 's16', 5, 2, ['-ch_mode', 'right_side']),
              (44100, 's16', 5, 2, ['-ch_mode', 'mid_side']), (44100, 's16', 5, 2, ['-lpc_type', 'none']),
              (44100, 's16', 5, 2, ['-lpc_type', 'fixed']), (11025, 's16', 5, 2, []), (192000, 's32', 5, 2, [])]
    files = [os.path.join(folder, 'case%d.flac' % i) for i in range(len(cases))]
    pool = concurrent.futures.ThreadPoolExecutor(8)

    def make(name, case):
        rate, kind, level, channels, more = case
        ffmpeg('-f', 'lavfi', '-i', sound + str(rate), '-ac', str(channels), '-sample_fmt', kind, '-c:a', 'flac',
               '-compression_level', str(level), '-metadata', 'title=Título ' + kind, '-metadata', 'artist=Someone',
               '-metadata', 'album=An album', *more, name)

    list(pool.map(make, files, cases))
    files += sys.argv[1:]

    def check(at):
        name = files[at]
        ours, theirs = (os.path.join(folder, '%s%d.raw' % (kind, at)) for kind in ('ours', 'theirs'))
        mix = ['-af', 'pan=stereo|c0=c0|c1=c1'] if at < len(cases) and cases[at][3] > 2 else ['-ac', '2']
        if at < len(cases) and cases[at][3] == 1:
            mix = ['-af', 'pan=stereo|c0=c0|c1=c0']
        ffmpeg('-i', name, '-map', '0:a:0', *mix, '-f', 's32le', '-c:a', 'pcm_s32le', theirs)
        told = run([exe, name, ours])
        a = samples(ours) if told.returncode == 0 else array.array('h')
        b = array.array('i')
        with open(theirs, 'rb') as f:
            b.frombytes(f.read())
        right = [max(-32768, min(32767, (v + 32768) >> 16)) for v in b]
        worst = max((abs(x - y) for x, y in zip(a, right)), default=99999)
        fine = len(a) == len(right) and worst == 0
        places = ''
        total = len(a) // 2
        for part in (0.0, 0.13, 0.5, 0.77, 0.995):
            if not total:
                break
            frame = int(total * part)
            told2 = run([exe, name, ours + '2', str(frame)])
            c = samples(ours + '2') if told2.returncode == 0 else array.array('h')
            same = c == a[frame * 2:]
            places += '.' if same else 'X'
            fine = fine and same
        what = cases[at][:4] + tuple(cases[at][4]) if at < len(cases) else os.path.basename(name)
        print('ok ' if fine else 'BAD', what, 'frames', total, 'of', len(right) // 2, 'worst', worst, 'seeks', places)
        if at in (0, 1) or at >= len(cases):
            print('   ', told.stdout.strip().replace('\n', ' | '))
        return not fine

    bad = sum(pool.map(check, range(len(files))))
    rng = random.Random(7)
    tries = []
    for i in range(400):
        with open(files[i % len(cases)], 'rb') as f:
            data = bytearray(f.read())
        for _ in range(rng.choice((1, 5, 60, 2000))):
            data[rng.randrange(0 if i % 3 == 0 else 200, len(data))] = rng.randrange(256)
        if i % 5 == 0:
            data = data[:rng.randrange(1, len(data))]
        broken = os.path.join(folder, 'broken%d.flac' % i)
        with open(broken, 'wb') as f:
            f.write(data)
        tries += [[exe, broken, broken + '.raw'], [exe, broken, broken + '.raw2', str(rng.randrange(400000))]]
    crashed = sum(done.returncode not in (0, 1) for done in pool.map(run, tries))
    print('damaged files: 800 runs,', crashed, 'crashes')
    print('ALL FINE' if not bad and not crashed else 'PROBLEMS: %d' % (bad + crashed))


main()
