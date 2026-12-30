"""A button that is held when F5 saves and released before F8 must not stay down after F8. No disc, no game.

A made-up game that never reads the controllers runs twice, once with buttons held while the quick save is made and once without. After the
quick load nothing is held in either run, so both machines must be the same. Recording is off: a new recording hands over all controllers
by itself and would hide the fault.
"""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from exec_chain import ROOT, bash
from run_ahead_elf import pixel_program


def states(runner, program, folder, *press):
    """The machine at the quick save (frame 3) and two frames after the load."""
    found = []
    for name, frame, keys in (('held', 3, ''), ('after', 9, '3:save,7:load')):
        work = folder / name
        work.mkdir(parents=True)
        file = work / 'machine.state'
        env = dict(os.environ, PS2_GS='cpu', PS2_EE_LIVE='0', SDL_AUDIODRIVER='dummy')
        if keys:
            env['PS2_TEST_KEYS'] = keys
        run = subprocess.run([runner, program, '--no-record', '--frames', str(frame + 1), '--quick-dir', work, '--save-state', f'{frame}:{file}', *press],
                             env=env, capture_output=True, text=True, errors='replace', timeout=120)
        if run.returncode or not file.is_file() or (keys and '[state] quick load ' not in run.stderr):
            raise RuntimeError(run.stderr[-3000:])
        found.append(file.read_bytes())
    return found


def main():
    name = 'quick-load-pads-test'
    work = ROOT / 'build' / name
    work.mkdir(parents=True, exist_ok=True)
    program, image = work / 'BOOT.ELF', work / 'test.iso'
    program.write_bytes(pixel_program())
    subprocess.run([sys.executable, 'scripts/mkiso.py', image, program], cwd=ROOT, check=True)
    subprocess.run([bash(), 'scripts/port.sh', name, image, '--native-only', '--no-explore'], cwd=ROOT, check=True)
    runner = ROOT / 'build' / f'native-{name}' / ('ps2run.exe' if os.name == 'nt' else 'ps2run')
    with tempfile.TemporaryDirectory(prefix='quick-load-pads-') as temp:
        held, after = states(runner, program, Path(temp) / 'pressed', '--press', '1:cross+lleft:3')
        plain, expected = states(runner, program, Path(temp) / 'plain')
    if held == plain:
        raise RuntimeError('the held button is not in the saved machine: this test shows nothing')
    if after != expected:
        raise RuntimeError('a button that was held at the quick save is still down after the quick load')
    print('After a quick load the game has the live controllers.')


if __name__ == '__main__':
    main()
