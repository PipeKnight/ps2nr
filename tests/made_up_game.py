"""Translates a game of two instructions, so that ps2run and the tests of the player's window can be built without a disc.

    python tests/made_up_game.py <eerecomp> <new folder>      then: cmake ... -DPS2_GENERATED=<new folder>

The program returns at once; nothing of a real game is in it."""
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

tool, out = Path(sys.argv[1]), Path(sys.argv[2])
if not tool.is_file():
    tool = tool.with_name(tool.name + '.exe')
BASE, words = 0x100000, (0x03E00008, 0)  # jr ra, nop
elf = bytearray(0x100 + 4 * len(words))
elf[:7] = b'\x7fELF\x01\x01\x01'
struct.pack_into('<HHIIIIIHHHHHH', elf, 16, 2, 8, 1, BASE, 52, 0, 0, 52, 32, 1, 40, 0, 0)
struct.pack_into('<8I', elf, 52, 1, 0x100, BASE, 0, 4 * len(words), 4 * len(words), 5, 4)
struct.pack_into(f'<{len(words)}I', elf, 0x100, *words)
with tempfile.TemporaryDirectory() as folder:
    path = Path(folder, 'made-up.elf')
    path.write_bytes(elf)
    run = subprocess.run([tool.resolve(), path, '--out', out.resolve()], capture_output=True, text=True)
made = sorted(p.name for p in out.glob('*')) if out.is_dir() else []
if run.returncode or not any(name.endswith('.cpp') for name in made):
    sys.exit(f'eerecomp: exit code {run.returncode}\n{run.stdout}{run.stderr}')
print('made-up game:', ', '.join(made))
