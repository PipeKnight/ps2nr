"""What the pictures of a game's films hold: whole pictures, or the upper and the lower lines in turn?

    python scripts/film_survey.py OUTPUT FROM TO -- RUNNER GAME [OPTION ...]

Plays the game to frame TO and looks at every picture from FROM on as the display gets it, one field each. A film made for a TV has the lines of one
picture between those of the one before; shown at the same height, half of the detail is lost and the picture shakes. For each second of 60 pictures:
  film    the video chip has decoded something
  new     pictures that differ from the one before; 12 of 60 is a film of 12 pictures a second
  fields  of the new ones, how many lie half a line above or below the one before, as the lines themselves tell
  turns   how many of those change their side each time, as fields do: near 100 % the film holds fields, near 50 % it is chance
OUTPUT then holds films.txt and two joined pictures of each stretch, to look at. They are art from the game: they stay on your computer."""
import os
from pathlib import Path
import re
import signal
import struct
import subprocess
import sys
import threading
import time
import zlib

SECOND = 60
AHEAD = 90  # pictures that may wait for this script; then the game is held, so that the disk does not fill and `film` belongs to the pictures beside it


def read_ppm(path):
    data = path.read_bytes()
    head = re.match(rb'P6\s+(\d+)\s+(\d+)\s+255\s', data)
    if not head or len(data) - head.end() != int(head[1]) * int(head[2]) * 3:
        return None
    return int(head[1]), int(head[2]), data[head.end():]


def lines_of(picture):
    """The green of every eighth pixel, line by line"""
    width, height, data = picture
    return [data[y * width * 3 + 1:(y + 1) * width * 3:24] for y in range(height)]


def side(a, b):
    """Where the lines of b lie against those of a: 1 half a line lower, -1 half a line higher, 0 the lines do not tell; None: the same picture"""
    if a == b:
        return None
    lower = higher = 0
    for y in range(4, len(a) - 5):  # a b a b: how far each line is from the middle of the two that would then lie around it
        above, here, below, other, after = a[y - 1], a[y], a[y + 1], b[y], b[y + 1]
        for p, q, r, s, t in zip(above, here, below, other, after):
            lower += abs(2 * s - q - r) + abs(2 * r - s - t)
            higher += abs(2 * s - p - q) + abs(2 * q - s - t)
    if min(lower, higher) > 0.94 * max(lower, higher):
        return 0
    return 1 if lower < higher else -1


def weigh(sides):
    """New pictures, those whose lines lie between, and how often the side changes from one to the next"""
    new = [s for s in sides if s is not None]
    told = [s for s in new if s]
    turns = sum(x != y for x, y in zip(told, told[1:]))
    return len(new), len(told), 100 * turns // max(len(told) - 1, 1)


def verdict(new, told, turns):
    if new < 4:
        return 'stands still'
    if told >= new * 0.6 and turns >= 85:
        return 'FIELDS'
    if told <= new * 0.3:
        return 'whole pictures, or nothing to tell'
    return 'unclear'


def joined(a, b, where):
    """Two pictures as one of twice the height"""
    width, height, one = a
    two = b[2]
    rows = []
    for y in range(height):
        rows += [p[y * width * 3:(y + 1) * width * 3] for p in ((one, two) if where > 0 else (two, one))]
    return width, height * 2, rows


def write_png(path, width, height, rows):
    def chunk(what, body):
        return struct.pack('>I', len(body)) + what + body + struct.pack('>I', zlib.crc32(what + body))
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0))
                     + chunk(b'IDAT', zlib.compress(b''.join(b'\0' + bytes(r) for r in rows), 6)) + chunk(b'IEND', b''))


def main():
    if '--' not in sys.argv or sys.argv.index('--') != 4:
        sys.exit(__doc__)
    out, first, last, command = Path(sys.argv[1]).resolve(), int(sys.argv[2]), int(sys.argv[3]), sys.argv[5:]
    out.mkdir(parents=True)
    pictures, bits = out / 'pictures', out / 'film-bits'
    pictures.mkdir()
    report = (out / 'films.txt').open('w', encoding='utf-8')

    def say(*words):
        print(*words, flush=True)
        print(*words, file=report, flush=True)

    with (out / 'run.log').open('wb') as log:
        game = subprocess.Popen([*command, '--frames', str(last), '--frame-every', '1', '--frames-dir', str(pictures)], env=dict(os.environ, PS2_DUMP_IPU_BITS=str(bits)),
                                stdin=subprocess.DEVNULL, stdout=log, stderr=log)
    ended = threading.Event()
    threading.Thread(target=lambda: (game.wait(), ended.set()), daemon=True).start()
    number, before, sides, size, seen, sample, began = None, None, [], (0, 0), 0, None, time.monotonic()
    held = False
    while True:
        stop = ended.is_set()
        ready = sorted((int(re.search(r'(\d+)\.ppm$', p.name)[1]), p) for p in pictures.glob('*.ppm'))
        if hasattr(signal, 'SIGSTOP') and not stop and held != (len(ready) > AHEAD):
            held = not held
            game.send_signal(signal.SIGSTOP if held else signal.SIGCONT)
        for at, path in ready if stop else ready[:-1]:  # the newest may not be written to its end
            picture = read_ppm(path) if at >= first else None
            path.unlink()
            if not picture:
                continue
            lines = lines_of(picture)
            where = side(before[1], lines) if before and before[0][:2] == picture[:2] else None
            if where and sample is None and len(sides) > 20:
                sample = joined(before[0], picture, where)
            if before is None or before[0][:2] != picture[:2] or where is not None:
                before = picture, lines
            sides.append(where)
            number, size = at, picture[:2]
            if len(sides) == SECOND:
                now = bits.stat().st_size if bits.is_file() else 0  # what the chip has read until now; the game may be a little ahead of this look
                new, told, turns = weigh(sides)
                say(f'{at - SECOND + 1:6d} to {at:6d}  {size[0]}x{size[1]}  film {"yes" if now > seen else "no ":3}  new {new:2d}  fields {told:2d}  turns {turns:3d} %  {verdict(new, told, turns)}')
                if sample and now > seen:
                    write_png(out / f'joined_{at:06d}.png', *sample)
                sides, seen, sample = [], now, None
        if stop:
            break
        if not ready:
            time.sleep(0.05)
    say(f'exit code {game.returncode}, to picture {number} in {time.monotonic() - began:.0f} s')
    pictures.rmdir()
    if bits.is_file():
        bits.unlink()
    return 1 if game.returncode else 0


if __name__ == '__main__':
    sys.exit(main())
