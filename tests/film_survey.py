"""scripts/film_survey.py with made-up films: fields that take turns, whole pictures, a film that repeats each picture, and a picture that stands still."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
GAME = '''
import math, os, pathlib, sys
args = sys.argv[1:]
last, folder = int(args[args.index("--frames") + 1]), pathlib.Path(args[args.index("--frames-dir") + 1])
W, H = 160, 64
def line(t, y):  # the line y of a picture of 2 * H lines, at the time t
    return bytes(v for x in range(W) for v in [int(120 + 60 * math.sin(y * 0.55 + x * 0.05) + 50 * math.sin(y * 1.1 + x * 0.21 + t * 0.02))] * 3)
made = {}
def picture(t, low, step):
    if (t, low, step) not in made:
        made.clear()
        made[t, low, step] = b"P6 %d %d 255\\n" % (W, H) + b"".join(line(t, y * step + low) for y in range(H))
    return made[t, low, step]
with open(os.environ["PS2_DUMP_IPU_BITS"], "wb", 0) as film:
    for n in range(1, last + 1):
        part = (n - 1) // 60
        if part != 3: film.write(b"x" * 100)
        data = picture(n, n % 2, 2) if part == 0 else picture(n, 0, 2) if part == 1 else picture(n // 3, n // 3 % 2, 2) if part == 2 else picture(0, 0, 2)
        (folder / f"frame_{n:06d}.ppm").write_bytes(data)
'''


def main():
    with tempfile.TemporaryDirectory() as temp:
        game = Path(temp, 'game.py')
        game.write_text(GAME, encoding='utf-8')
        run = subprocess.run([sys.executable, ROOT / 'scripts/film_survey.py', Path(temp, 'out'), '1', '240', '--', sys.executable, game], capture_output=True, text=True, timeout=300)
        rows = [line for line in run.stdout.splitlines() if re.match(r'\s*\d+ to', line)]
        wanted = [('new 59', 'FIELDS'), ('new 60', 'whole pictures'), ('new 2', 'FIELDS'), ('new  1', 'stands still')]
        good = run.returncode == 0 and len(rows) == 4 and all(a in row and b in row for row, (a, b) in zip(rows, wanted)) and not Path(temp, 'out/pictures').exists() and any(Path(temp, 'out').glob('joined_*.png'))
        print(run.stdout + run.stderr if not good else '\n'.join(rows))
        print(f'film survey: {int(not good)} failed')
        return int(not good)


if __name__ == '__main__':
    sys.exit(main())
