"""A button that is held when F5 saves and released before F8 must not stay down after F8. No disc, no game.

A made-up game that never reads the controllers runs twice, once with buttons held while the quick save is made and once without. After the
quick load nothing is held in either run, so both machines must be the same. Recording is off: a new recording hands over all controllers
by itself and would hide the fault.

The same program then gets quick saves and state files of other versions: each must be refused with a message that says what is wrong, and
the game goes on.

It also runs in a window without a screen: with PS2_VU_LIVE_DRAIN=1 a run with a frame limit fails when the live compiler could not do its
work, whether the game runs on the window's thread or on its own.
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


def other_versions(runner, program, folder):
    folder.mkdir()
    file = folder / 'machine.state'
    env = dict(os.environ, PS2_GS='cpu', PS2_EE_LIVE='0', SDL_AUDIODRIVER='dummy')

    def play(frames, *more, keys=''):
        return subprocess.run([runner, program, '--no-record', '--frames', str(frames), '--quick-dir', folder, *more], capture_output=True, text=True,
                              errors='replace', timeout=120, env=dict(env, PS2_TEST_KEYS=keys) if keys else env)

    play(6, '--save-state', f'4:{file}', keys='3:save')
    quick, = folder.rglob('quick_*.state')
    good, state = quick.read_bytes(), file.read_bytes()
    at = 8  # behind the magic word
    now = int.from_bytes(good[at:at + 4], 'little')
    if not 4 < now < 1000 or state[:12] != good[:12]:
        raise RuntimeError(f'no version number where it was expected: {good[:16]!r}')

    def version(data, number):
        return data[:at] + number.to_bytes(4, 'little') + data[at + 4:]

    for data, words in ((version(good, now + 1), 'The newest quick save needs a newer version of the program: '), (version(good, 3), 'The newest quick save cannot be used: '),
                        (good[:len(good) // 2], 'The newest quick save cannot be used: '), (good, 'Loaded (F8)')):
        quick.write_bytes(data)
        run = play(8, keys='3:load')
        if run.returncode or f'[keys] {words}' not in run.stderr or 'stopped after 8 frames' not in run.stderr and data is not good:
            raise RuntimeError(f'expected "{words}":\n{run.stderr[-3000:]}')
    for number, words in ((now + 1, 'a newer build'), (3, 'too old a build')):
        file.write_bytes(version(state, number))
        run = play(8, '--load-state', file)
        if not run.returncode or f'this state was saved by {words} of the program (state version {number}; this build reads 4 to {now})' not in run.stderr:
            raise RuntimeError(f'expected "{words}":\n{run.stderr[-3000:]}')


def window_runs(runner, program, folder):
    folder.mkdir()
    for thread in {}, {'PS2_ONE_THREAD': '1'}:
        for drain, live, fails in ('1', '0', True), ('0', '0', False), ('1', '1', False):
            env = dict(os.environ, PS2_GS='cpu', PS2_EE_LIVE='0', PS2_VU_LIVE=live, PS2_VU_LIVE_DRAIN=drain, SDL_AUDIODRIVER='dummy',
                       SDL_VIDEODRIVER='dummy', PS2_SDL_RENDERER='1', **thread)  # through SDL: the dummy driver has no Metal window on a Mac
            run = subprocess.run([runner, program, '--window', '--no-record', '--frames', '10', '--quick-dir', folder], env=env, capture_output=True,
                                 text=True, errors='replace', timeout=120)
            told = '[vu-live] window run did not finish compiling the queued programs' in run.stderr
            if '[window] ' not in run.stderr or bool(run.returncode) != fails or told != fails:
                raise RuntimeError(f'{thread} drain {drain}, live compiler {live}: ended with {run.returncode}\n{run.stderr[-3000:]}')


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
    with tempfile.TemporaryDirectory(prefix='quick-load-versions-') as temp:
        other_versions(runner, program, Path(temp) / 'states')
    print('Saves of other versions are refused with the reason.')
    with tempfile.TemporaryDirectory(prefix='quick-load-window-') as temp:
        window_runs(runner, program, Path(temp) / 'window')
    print('A window run says when the live compiler could not finish.')


if __name__ == '__main__':
    main()
