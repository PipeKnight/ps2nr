"""Shapes that share textures: decoded ahead and read in place give the same graphics memory. No game needed.

    python3 tests/texture_share.py [--runtime build/runtime-native-.../libps2runtime.a] [--scale 1 --scale 2]

Needs a graphics card, or a driver that draws on the processor (PS2_GPU_SOFTWARE_ADAPTER=1). Prints how many textures were decoded, so two
builds can be compared: a change to the look-up must not decode more.
"""
import argparse
import glob
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from self_read_tri import ROOT, build, is_no_adapter  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--runtime')
    ap.add_argument('--scale', type=int, action='append')
    o = ap.parse_args()
    runtime = o.runtime
    if not runtime:
        found = sorted(glob.glob(os.path.join(ROOT, 'build', 'runtime-native-*', 'libps2runtime.a')), key=os.path.getmtime)
        if not found:
            sys.exit('no build/runtime-native-*/libps2runtime.a: pass --runtime')
        runtime = found[-1]
    exe = os.path.join(ROOT, 'build', 'texture-share-test' + ('.exe' if os.name == 'nt' else ''))
    build(runtime, os.path.join(ROOT, 'tests', 'texture_share.cpp'), exe)
    failed = 0
    for scale in o.scale or [1, 2]:
        got = {}
        for decode in '1', '0':
            env = {k: v for k, v in os.environ.items() if not k.startswith(('PS2_DECODE', 'PS2_GS_SHADER', 'PS2_TEX_'))}
            env.update(PS2_GS='gpu', PS2_SCALE=str(scale), PS2_GPU_HW='0', PS2_DECODE=decode)
            r = subprocess.run([exe], capture_output=True, text=True, env=env, timeout=600)
            if r.returncode == 77 and is_no_adapter(r.stderr):
                print('texture share: skipped (no graphics adapter)')
                return 77
            count = re.findall(r'\bdecode (\d+)', ' '.join(line for line in r.stderr.splitlines() if 'dispatches:' in line))
            pictures = [line for line in r.stdout.splitlines() if line.startswith('BATCH ')]
            if r.returncode or len(pictures) != 8 or not count:
                sys.stderr.write(r.stderr[-2500:])
                print('scale %d, PS2_DECODE=%s: exit %d, %d of 8 batches' % (scale, decode, r.returncode, len(pictures)))
                failed += 1
            got[decode] = pictures, int(count[-1]) if count else -1
        same = got['1'][0] == got['0'][0]
        decoded = got['1'][1] > 0 and got['0'][1] == 0
        failed += not same or not decoded
        print('scale %d: memory %s, decode passes %d ahead and %d in place' % (scale, 'the same' if same else 'DIFFERS', got['1'][1], got['0'][1]))
    print('texture share: %d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
