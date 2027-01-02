"""Windows: the thread that shows the pictures sends the window a message, and the window's thread answers while it waits for it. No disc, no game.

A made-up game that draws for ever runs in a real window on Direct3D 12, drawn by Microsoft's software device. PS2_TEST_PRESENT_MESSAGE=1 sends a
message before every picture that the submit thread shows, as a driver may do. If the window's thread only waited for the helper, both would wait for
ever. At least 20 of 100 pictures have to go that way, or nothing was tested. The last run shows its pictures with the look FSR 1 and its two passes."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

from exec_chain import ROOT, bash
from run_ahead_elf import pixel_program

FRAMES, SHOWN = 100, 20
BOTH = {'PS2_TILE_THREAD': '1', 'PS2_GPU_SUBMIT_THREAD': '1'}


def main():
    name = 'present-message-test'
    work = ROOT / 'build' / name
    work.mkdir(parents=True, exist_ok=True)
    program, image = work / 'BOOT.ELF', work / 'test.iso'
    program.write_bytes(pixel_program())
    subprocess.run([sys.executable, 'scripts/mkiso.py', image, program], cwd=ROOT, check=True)
    subprocess.run([bash(), 'scripts/port.sh', name, image, '--native-only', '--no-explore'], cwd=ROOT, check=True)
    runner = ROOT / 'build' / f'native-{name}' / 'ps2run.exe'
    failed = 0
    with tempfile.TemporaryDirectory(prefix='present-message-', ignore_cleanup_errors=True) as temp:
        folder = Path(temp)
        for what, more in (('without the helpers, VSync off', {'PS2_TILE_THREAD': '0', 'PS2_GPU_SUBMIT_THREAD': '0', 'PS2_PRESENT_MODE': 'immediate'}), ('with both', BOTH),
                           ('with both, each job up to 3 ms late', dict(BOTH, PS2_TEST_SUBMIT_DELAY='3000')), ('with both, enlarged by FSR 1', dict(BOTH, PS2_LOOK='fsr1'))):
            env = {k: v for k, v in os.environ.items() if not k.startswith(('PS2_', 'SDL_'))}
            env.update(SDL_AUDIODRIVER='dummy', PS2_PAD_NO_HARDWARE='1', PS2_KEYS=str(folder / 'keys.ini'), PS2_EE_LIVE='0', PS2_VU_LIVE='0', PS2_GPU_BACKEND='dx12',
                       PS2_GPU_SOFTWARE_ADAPTER='1', PS2_TEST_PRESENT_MESSAGE='1', PS2_PRESENT_SKIP='0', PS2_NO_LIMIT='1', PS2_AUTO_SCALE='0', PS2_SCALE='1', **more)
            began = time.monotonic()
            try:
                run = subprocess.run([runner, program, '--window', '--no-record', '--frames', str(FRAMES), '--quick-dir', folder, '--memcard', folder / 'card.ps2'],
                                     env=env, cwd=folder, stdin=subprocess.DEVNULL, capture_output=True, timeout=600)
                code, said = run.returncode, run.stderr
            except subprocess.TimeoutExpired as late:
                code, said = 'none, stopped after 600 s', late.stderr or b''
            said = said.decode('utf-8', 'replace')
            handed = int((re.findall(r'^\[gpu\] (\d+) submits', said, re.M) or ['0'])[-1])
            answers = max(map(int, re.findall(r'the window answered the submit thread, (\d+)', said)), default=0)
            good = (code == 0 and ' on Direct3D 12' in said and f'stopped after {FRAMES} frames' in said and handed >= SHOWN
                    and bool(re.search(r'^\[video\] FSR 1: \d+x\d+ to \d+x\d+', said, re.M)) == ('PS2_LOOK' in more) and '[gpu] error' not in said
                    and ('PS2_PRESENT_MODE' not in more or 'presenting with Immediate' in said and 'offer it: ignored' not in said)
                    and (answers >= SHOWN if more['PS2_GPU_SUBMIT_THREAD'] == '1' else answers == 0))
            failed += not good
            print('ok  ' if good else 'FAIL', f'{what}: exit code {code}, {handed} hand-overs, at least {answers} answers, {time.monotonic() - began:.0f} s',
                  '' if good else said[-4000:], flush=True)
    print(f'present message: {failed} failed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
