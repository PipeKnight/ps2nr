"""How far replaced textures reach in a game: do they have the same name in every run, and how much of the picture do they cover?

    python scripts/texture_survey.py OUTPUT FROM EVERY -- RUNNER GAME [OPTION ...]

Plays the same piece of the game several times with the compute renderer; the options must lead to the same pictures each time (a saved state or button
presses) and contain --frames. Pictures are kept from frame FROM on, one in EVERY.
  1, 2   write out the textures, twice: the names must agree, and so must the pictures
  paint  every texture is replaced by one of its own size in one loud colour: the pixels that change are those which replaced textures reach
  large  every texture is replaced by itself at twice the size, each pixel four times: the picture should stay nearly as it was
  cpu    as `paint` with the renderer without a graphics chip, which ignores replacements today
OUTPUT then holds the pictures, the textures and survey.txt. All of it is art from the game: it stays on your computer. Standard library only."""
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import time
import zlib

LOUD = (255, 0, 255)


def read_png(path):
    """Width, height and the pixels of an RGBA file as the engine writes them"""
    data = path.read_bytes()
    width, height, depth, kind = struct.unpack('>IIBB', data[16:26])
    if data[:8] != b'\x89PNG\r\n\x1a\n' or (depth, kind) != (8, 6):
        raise ValueError(f'{path.name}: not a texture that the engine wrote')
    at, packed = 8, b''
    while at < len(data):
        size, what = struct.unpack('>I4s', data[at:at + 8])
        packed += data[at + 8:at + 8 + size] if what == b'IDAT' else b''
        at += size + 12
    raw, rows, up = zlib.decompress(packed), [], bytearray(width * 4)
    for y in range(height):
        start = y * (width * 4 + 1)
        row = bytearray(raw[start + 1:start + 1 + width * 4])
        if raw[start] == 1:
            for i in range(4, len(row)):
                row[i] = (row[i] + row[i - 4]) & 255
        elif raw[start] == 2:
            row = bytearray((a + b) & 255 for a, b in zip(row, up))
        elif raw[start]:
            raise ValueError(f'{path.name}: row filter {raw[start]}')
        rows.append(bytes(row))
        up = row
    return width, height, rows


def write_png(path, width, height, rows, channels):
    def chunk(what, body):
        return struct.pack('>I', len(body)) + what + body + struct.pack('>I', zlib.crc32(what + body))
    raw = b''.join(b'\0' + row for row in rows)
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 6 if channels == 4 else 2, 0, 0, 0))
                     + chunk(b'IDAT', zlib.compress(raw, 1)) + chunk(b'IEND', b''))


def painted(width, height, rows):
    return width, height, [b''.join(bytes(LOUD) + row[i + 3:i + 4] for i in range(0, width * 4, 4)) for row in rows]


def large(width, height, rows):
    wide = [b''.join(row[i:i + 4] * 2 for i in range(0, width * 4, 4)) for row in rows]
    return width * 2, height * 2, [row for row in wide for _ in range(2)]


def read_ppm(path):
    data = path.read_bytes()
    head = re.match(rb'P6\s+(\d+)\s+(\d+)\s+255\s', data)
    return int(head[1]), int(head[2]), data[head.end():]


def compare(a, b):
    """Of the pictures with the same name: the share of pixels with a difference above 8, in percent, the mean difference, and the identical pictures"""
    names = sorted({p.name for p in a.glob('*.ppm')} & {p.name for p in b.glob('*.ppm')})
    changed = total = same = far = 0
    for name in names:
        (w, h, one), (w2, h2, two) = read_ppm(a / name), read_ppm(b / name)
        same += one == two
        if (w, h) != (w2, h2):
            return f'{name} has another size'
        if one != two:
            for i in range(0, len(one), 12):  # every fourth pixel
                d = max(abs(one[i] - two[i]), abs(one[i + 1] - two[i + 1]), abs(one[i + 2] - two[i + 2]))
                changed += d > 8
                far += d
        total += w * h // 4
    return f'{len(names)} pictures, {same} identical, {100 * changed / max(total, 1):.1f} % of the pixels changed, mean difference {far / max(total, 1):.2f} of 255'


def names_of(folder):
    lines = (folder / 'textures_index.tsv').read_text().splitlines() if (folder / 'textures_index.tsv').is_file() else []
    return {f[0]: (int(f[1]), int(f[2])) for f in (line.split('\t') for line in lines if line and not line.startswith('#'))}


def main():
    if '--' not in sys.argv or sys.argv.index('--') != 4 or '--frames' not in sys.argv:
        sys.exit(__doc__)
    out, first, every = Path(sys.argv[1]).resolve(), int(sys.argv[2]), int(sys.argv[3])
    command = sys.argv[5:]
    out.mkdir(parents=True)
    report = (out / 'survey.txt').open('w', encoding='utf-8')

    def say(*words):
        print(*words, flush=True)
        print(*words, file=report, flush=True)

    def play(name, **more):
        pictures = out / f'pictures-{name}'
        pictures.mkdir()
        env = {k: v for k, v in os.environ.items() if k not in ('PS2_TEX_DUMP', 'PS2_TEX_OVERRIDES', 'PS2_TEX_OVERRIDE_DIR', 'PS2_TEX_PACK', 'PS2_TEX_OVERRIDE_ALL')}
        env.update({k: str(v) for k, v in more.items()})
        began = time.monotonic()
        with (out / f'{name}.log').open('wb') as log:
            code = subprocess.run([*command, '--frame-every', str(every), '--frames-dir', pictures], env=env, stdin=subprocess.DEVNULL, stdout=log, stderr=log).returncode
        for picture in pictures.glob('*.ppm'):
            if int(re.search(r'(\d+)\.ppm$', picture.name)[1]) < first:
                picture.unlink()
        say(f'{name}: exit code {code}, {len(list(pictures.glob("*.ppm")))} pictures, {time.monotonic() - began:.0f} s')
        return pictures

    one, two = play('1', PS2_TEX_DUMP=out / 'textures-1'), play('2', PS2_TEX_DUMP=out / 'textures-2')
    a, b = names_of(out / 'textures-1'), names_of(out / 'textures-2')
    say(f'  textures: {len(a)} and {len(b)}, {len(a.keys() & b.keys())} names in both; only in one run: {sorted(a.keys() ^ b.keys())[:20]}')
    say('  the same pictures twice:', compare(one, two))
    sizes = {}
    for size in a.values():
        sizes[size] = sizes.get(size, 0) + 1
    say('  sizes:', ', '.join(f'{w}x{h}: {n}' for (w, h), n in sorted(sizes.items(), key=lambda s: -s[1])))
    for what, change in (('paint', painted), ('large', large)):
        folder = out / f'textures-{what}'
        folder.mkdir()
        shutil.copyfile(out / 'textures-1/textures_index.tsv', folder / 'textures_index.tsv')
        for key in a:
            write_png(folder / f'{key}.png', *change(*read_png(out / 'textures-1' / f'{key}.png')), 4)
    plain = play('plain')
    say('  writing textures out does not change the pictures:', compare(one, plain))
    for what in ('paint', 'large'):
        say(f'  {what}:', compare(plain, play(what, PS2_TEX_OVERRIDES=out / f'textures-{what}')))
    say('  cpu:', compare(play('cpu-plain', PS2_GS='cpu'), play('cpu', PS2_GS='cpu', PS2_TEX_OVERRIDES=out / 'textures-paint')))
    for name in sorted(p.name for p in plain.glob('*.ppm')):  # side by side, to look at
        w, h, _ = read_ppm(plain / name)
        parts = [read_ppm(out / f'pictures-{what}' / name)[2] for what in ('plain', 'paint', 'large')]
        write_png(out / f'{Path(name).stem}.png', w * 3, h, [b''.join(p[y * w * 3:(y + 1) * w * 3] for p in parts) for y in range(h)], 3)


if __name__ == '__main__':
    main()
