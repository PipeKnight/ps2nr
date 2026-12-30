"""Many palette loads in one command leave the same palette as one after the other. No game needed.

    python3 tests/clut_loads.py [--runtime build/runtime-native-.../libps2runtime.a]

Needs a graphics card, or a driver that draws on the processor (PS2_GPU_SOFTWARE_ADAPTER=1).
"""
import argparse
import glob
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from self_read_tri import ROOT, build, is_no_adapter  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--runtime')
    o = ap.parse_args()
    runtime = o.runtime
    if not runtime:
        found = sorted(glob.glob(os.path.join(ROOT, 'build', 'runtime-native-*', 'libps2runtime.a')), key=os.path.getmtime)
        if not found:
            sys.exit('no build/runtime-native-*/libps2runtime.a: pass --runtime')
        runtime = found[-1]
    exe = os.path.join(ROOT, 'build', 'clut-loads-test' + ('.exe' if os.name == 'nt' else ''))
    build(runtime, os.path.join(ROOT, 'tests', 'clut_loads.cpp'), exe)
    r = subprocess.run([exe], capture_output=True, text=True, env=dict(os.environ, PS2_GS='gpu', PS2_SCALE='1', PS2_GPU_HW='0'), timeout=600)
    if r.returncode == 77 and is_no_adapter(r.stderr):
        print('clut loads: skipped (no graphics adapter)')
        return 77
    print(r.stdout, end='')
    if r.returncode:
        sys.stderr.write(r.stderr[-2500:])
    return 1 if r.returncode else 0


if __name__ == '__main__':
    sys.exit(main())
