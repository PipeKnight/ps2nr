#!/usr/bin/env python3
"""Builds and runs the tests that tests/suite.txt lists, several at a time, and says at the end what failed.

    python3 tests/suite.py --build build/ci                    the tests of a push (group "push")
    python3 tests/suite.py --build build/ci --group nightly    another group; may be given more than once
    python3 tests/suite.py --build build/ci --only vif         only the lines that contain this text
    python3 tests/suite.py --build build/san --sanitized       a build with ASan and UBSan: only what runs its programs, with four times the time
    python3 tests/suite.py --build build/ci --unlisted         in an exported SDK: also the tests its profile brings along
    python3 tests/suite.py --build build/ci --group card --profile    in an exported SDK: only the programs its profile brings along
    python3 tests/suite.py --list                              what would run on this system
    python3 tests/suite.py --check                             is every test of the repository in the list?

A test passes when it ends with 0. Nothing else counts as passed: a program that cannot be built, one that ends with 77 ("skipped, no
compiler"), one that crashes and one that runs past its limit all fail the run. Only a line with @may-skip may end with 77; it is then named
as skipped, with its reason, at the end of the run like the failed ones. Every test has a folder of its own as its current folder.
What a test printed is shown when it fails and is kept in <build>/suite/<number>-<name>.log.
"""
import argparse
import concurrent.futures
import os
import platform
import re
import shutil
import signal
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LIST = ROOT / 'tests/suite.txt'
GROUPS = ('push', 'nightly', 'port', 'host', 'card', 'own', 'tool')
SYSTEMS = {'windows': os.name == 'nt', 'unix': os.name != 'nt', 'linux': sys.platform.startswith('linux'), 'macos': sys.platform == 'darwin',
           'not-macos': sys.platform != 'darwin', 'x86': platform.machine().lower() in ('amd64', 'x86_64')}


HELPERS = ('ps2dvdread',)  # programs of a profile that are no tests


class Test:
    def __init__(self, line, number):
        words = line.split('#')[0].split()
        self.line, self.number = number, 0
        self.group, words = words[0], words[1:]
        self.sanitized_nightly = False
        self.env, self.alone, self.seconds, self.here, self.needs, self.profile = {}, False, 300, True, None, False
        self.may_skip = False
        while words and (words[0][0] == '@' or re.match(r'[A-Z][A-Z0-9_]*=', words[0])):
            word = words.pop(0)
            if word == '@alone':
                self.alone = True
            elif word == '@profile':
                self.profile = True
            elif word == '@may-skip':
                self.may_skip = True
            elif word.startswith('@needs='):
                self.needs = word[7:]
            elif word == '@sanitized=nightly':
                self.sanitized_nightly = True
            elif word.startswith('@seconds='):
                self.seconds = int(word[9:])
            elif word[1:] in SYSTEMS:
                self.here = self.here and SYSTEMS[word[1:]]
            elif word[0] == '@':
                raise ValueError(f'tests/suite.txt:{number}: unknown word {word}')
            else:
                name, value = word.split('=', 1)
                self.env[name] = value
        if self.group not in GROUPS or not words:
            raise ValueError(f'tests/suite.txt:{number}: cannot read this line')
        self.words = words
        self.sanitized = False
        self.text = ' '.join(words)
        self.name = ' '.join([*(f'{k}={v}' for k, v in self.env.items()), self.text])  # as it is shown: the list may run a program in several ways
        self.script = words[0] if words[0].endswith(('.py', '.ps1')) else None

    def programs(self):
        """The build targets this test needs."""
        named = [] if self.script else [self.words[0]]
        return named + [w[6:] for w in self.words if w.startswith('{bin}/')]


def read_list(text=None):
    lines = (LIST.read_text(encoding='utf-8') if text is None else text).splitlines()
    tests = [Test(line, n) for n, line in enumerate(lines, 1) if line.split('#')[0].strip()]
    for n, test in enumerate(tests, 1):
        test.number = n
    return tests


def missing():
    """Tests of the repository that the list does not name, and names in the list that no longer exist."""
    tests = read_list()
    listed = {w for t in tests for w in [t.words[0], *t.programs()]}
    profile = {t.words[0] for t in tests if t.profile}
    cmake = (ROOT / 'CMakeLists.txt').read_text(encoding='utf-8')
    targets = set(re.findall(r'add_executable\((ps2\w*)', cmake)) - {'ps2run', 'ps2web'}
    scripts = {f'tests/{p.name}' for p in (ROOT / 'tests').iterdir() if p.suffix in ('.py', '.ps1')} - {'tests/suite.py'}
    here = {name for name in listed if name.endswith(('.py', '.ps1')) and not (ROOT / name).is_file()}
    return sorted((targets | scripts) - listed), sorted(here | {n for n in listed if n.startswith('ps2')} - targets - profile - {'ps2run'})


def powershell():
    return str(Path(os.environ.get('SystemRoot', r'C:\Windows')) / 'System32/WindowsPowerShell/v1.0/powershell.exe')


def reasons(lines, checks=10, more=20):
    """The failed checks that stand far above the end of a log, each with what it said about it."""
    out, left = [], 0
    for line in lines:
        if 'FAIL' in line:
            if not checks:
                break
            checks, left = checks - 1, more + 1
        elif line.startswith('ok '):
            left = 0
        if left:
            out.append(line)
            left -= 1
    return out


def stop(process):
    """Ends a test that ran past its limit, with the programs it started."""
    if os.name == 'nt':
        subprocess.run(['taskkill', '/F', '/T', '/PID', str(process.pid)], capture_output=True)
    else:
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
    process.wait()


class Skip(str):
    """Why a test could not run here."""


def skip_reason(test, code, log):
    """The reason after 'SKIP:' when this test may skip and did. Without a reason it is a failure like any other."""
    if code != 77 or not test.may_skip:
        return None
    said = log.read_text(encoding='utf-8', errors='replace').splitlines()
    return next((Skip(line[5:].strip()) for line in said if line.startswith('SKIP:') and line[5:].strip()), None)


def run(test, names, logs):
    name = re.sub(r'[^\w.-]+', '_', f'{test.number:03}-{Path(test.words[0]).name}')
    work = logs / name
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    names = dict(names, work=work.as_posix())

    def fill(word):
        return re.sub(r'\{(\w+)\}', lambda m: names[m[1]], word)

    words = [fill(w) for w in test.words]
    exe = '.exe' if os.name == 'nt' else ''
    words = [w + exe if o.startswith('{bin}/') else w for o, w in zip(test.words, words)]
    if test.script and test.script.endswith('.py'):
        command = [sys.executable, '-B', str(ROOT / words[0]), *words[1:]]
    elif test.script:
        command = [powershell(), '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', str(ROOT / words[0]), *words[1:]]
    else:
        command = [str(Path(names['bin']) / (words[0] + exe)), *words[1:]]
    env = dict(os.environ, **{k: fill(v) for k, v in test.env.items()})
    if test.sanitized:
        for name_, options in SANITIZERS.items():
            env[name_] = f'{options}:log_path={work.as_posix()}/sanitizer'
    dlls = ROOT / 'third_party/sdl2/bin'
    if os.name == 'nt' and dlls.is_dir():
        env['PATH'] = f'{dlls}{os.pathsep}{env["PATH"]}'  # SDL2.dll, which a finished game has beside it
    log = logs / f'{name}.log'
    started = time.monotonic()
    with open(log, 'wb') as out:
        try:
            process = subprocess.Popen(command, cwd=work, env=env, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT,
                                       start_new_session=os.name != 'nt')
        except OSError as error:
            out.write(str(error).encode())
            return test, 'does not start', 0.0, log
        try:
            code = process.wait(timeout=test.seconds)
            result = '' if code == 0 else reason if (reason := skip_reason(test, code, log)) else f'ended with {code if code < 0x80000000 else hex(code)}'
        except subprocess.TimeoutExpired:
            stop(process)
            result = f'ran past its limit of {test.seconds} s'
    return test, result, time.monotonic() - started, log


REPORT = re.compile(r'ERROR: \w*Sanitizer|: runtime error: ')
# Memory that is kept until the process ends is no fault here: the program ends without giving it back, on purpose.
SANITIZERS = {'ASAN_OPTIONS': 'detect_leaks=0:strict_string_checks=1:detect_stack_use_after_return=1', 'UBSAN_OPTIONS': 'print_stacktrace=1'}
PLANTED = (('none', None), ('read', 'heap-buffer-overflow'), ('overflow', 'signed integer overflow'))  # tests/sanitizer_faults.cpp


def reports(text):
    """What the sanitizers found, each place once. UBSan goes on after a finding, so the exit code alone does not show it."""
    return list(dict.fromkeys(line.strip() for line in text.splitlines() if REPORT.search(line)))


def findings(log):
    """All reports of one test. They stand in files of their own beside its log, as a script may keep the output of its programs to itself."""
    return '\n'.join(p.read_text(encoding='utf-8', errors='replace') for p in sorted(log.with_suffix('').glob('sanitizer.*')))


def instrumented(library):
    """How many checks of ASan and UBSan the engine library calls. A program is no proof: linking alone puts the sanitizers' own code into it."""
    data = library.read_bytes() if library.is_file() else b''
    return data.count(b'__asan_report_'), data.count(b'__ubsan_handle_')


def find_planted_faults(names, logs):
    """What is wrong with this build's sanitizers: '' when they report each fault made on purpose, and nothing without one."""
    wrong = []
    for number, (fault, want) in enumerate(PLANTED, 997):
        test = Test(f'own ps2sanitizertest {fault}', 0)
        test.sanitized, test.number = True, number
        _, result, _, log = run(test, names, logs)
        text = findings(log)
        found = reports(text)
        said = log.read_text(encoding='utf-8', errors='replace').strip()
        print(f'suite: planted fault "{fault}": {result or "ended with 0"}, said "{said[:200]}", reported: {"; ".join(found) or "nothing"}')
        if (want is None and found) or (want and not any(want in line for line in found)) or not (text or log.stat().st_size):
            wrong.append(f'{fault}: ' + ('; '.join(found) or 'nothing reported'))
        elif fault == 'read' and 'inflate_raw' not in text:
            wrong.append('read: not reported inside the engine library')
    return ', '.join(wrong)


def targets_in(listing):
    """The names in the output of `ninja -t targets all`. A program is `ps2x: phony` and `ps2x.exe: CXX_...` on Windows, elsewhere only `ps2x: CXX_...`."""
    return set(re.findall(r'(?m)^(\S+): \S', listing))


def cached(build, name):
    found = re.search(rf'^{name}(?::\w+)?=(.*)$', (build / 'CMakeCache.txt').read_text(encoding='utf-8', errors='replace'), re.M)
    return found[1] if found else ''


def main():
    for stream in sys.stdout, sys.stderr:  # a letter that the code page of Windows lacks ended the whole list, and the reason was never seen
        stream.reconfigure(encoding='utf-8', errors='backslashreplace')
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--build', type=Path, help='a configured build folder (cmake -S . -B build/ci -G Ninja ...)')
    parser.add_argument('--tools', type=Path, default=ROOT / 'build/tools', help='the folder with eerecomp and vurecomp')
    parser.add_argument('--group', action='append', choices=GROUPS[:5])
    parser.add_argument('--only', default='')
    parser.add_argument('--jobs', type=int, default=min(4, os.cpu_count() or 1))
    parser.add_argument('--no-build', action='store_true', help='the programs are there already')
    parser.add_argument('--unlisted', action='store_true')
    parser.add_argument('--profile', action='store_true', help='only the programs that this SDK has from its profile')
    parser.add_argument('--sanitized', action='store_true', help='a finding of ASan or UBSan in the output of a test fails it')
    parser.add_argument('--list', action='store_true')
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()

    if args.check:
        absent, gone = missing()
        for name in absent:
            print(f'{name} is not in tests/suite.txt')
        for name in gone:
            print(f'tests/suite.txt names {name}, which does not exist')
        print(f'test list: {len(absent) + len(gone)} failed')
        return 1 if absent or gone else 0

    groups = args.group or ['push']
    tests = [t for t in read_list() if t.group in groups and t.here and args.only in t.name and (t.profile or not args.profile)]
    if args.sanitized:
        # Left out: scripts that test the recompilers or Python code, or build programs of their own. Nothing of this build runs in them.
        # The rest is stopped by the same limits as always, four times as long.
        # At night the longest tests of a push come back. The nightly group itself stays out: hours, on the same code.
        tests = [t for t in tests if t.group != 'nightly' and (not t.script or '{bin}/' in t.text or '{chdunpack}' in t.text)
                 and ('nightly' in groups or not t.sanitized_nightly)]
        for test in tests:
            test.sanitized, test.seconds = True, test.seconds * 4
    if args.unlisted:
        tests += [Test(f'push {name}', 0) for name in missing()[0] if name.startswith('ps2') and name not in HELPERS]
    if args.list:
        print('\n'.join(f'{t.group:8} {t.name}' for t in tests))
        return 0
    if not tests:
        sys.exit('no test matches')
    if not args.build or not (args.build / 'CMakeCache.txt').is_file():
        sys.exit('--build: configure this folder first (cmake -S . -B build/ci -G Ninja -DCMAKE_BUILD_TYPE=Release)')

    build, tools, exe = args.build.resolve(), args.tools.resolve(), '.exe' if os.name == 'nt' else ''
    names = {'bin': build.as_posix(), 'root': ROOT.as_posix(), 'cxx': cached(build, 'CMAKE_CXX_COMPILER'),
             'runtime': (build / 'libps2runtime.a').as_posix(), 'chdunpack': (build / f'chdunpack{exe}').as_posix(),
             'eerecomp': (tools / f'eerecomp{exe}').as_posix(), 'vurecomp': (tools / f'vurecomp{exe}').as_posix()}
    logs = build / 'suite'
    logs.mkdir(exist_ok=True)

    skipped = []

    def skip(test, why):
        print(f'skip          {test.name}: {why}', flush=True)
        skipped.append((test, why))

    for test in [t for t in tests if t.needs and not (ROOT / t.needs).exists()]:
        skip(test, f'{test.needs} is not here')
        tests.remove(test)

    code = 0
    if not args.no_build and any(t.programs() or '{' in t.text for t in tests):
        programs = {p for t in tests for p in t.programs()} | ({'ps2sanitizertest'} if args.sanitized else set())
        programs |= {'ps2runtime'} if any('{runtime}' in t.text for t in tests) else set()
        programs |= {'chdunpack'} if any('{chdunpack}' in t.text for t in tests) else set()
        # An SDK knows only the programs of its own CMakeLists.txt, and some only with a game. One unknown name would stop ninja before it
        # builds anything. A test of the engine that is not there fails below; one that a profile brings along is left out.
        ninja = cached(build, 'CMAKE_MAKE_PROGRAM') or 'ninja'
        known = targets_in(subprocess.run([ninja, '-C', str(build), '-t', 'targets', 'all'], capture_output=True, text=True, check=True).stdout)
        for test in [t for t in tests if (t.profile or not t.number) and not set(t.programs()) <= known]:
            skip(test, 'only the SDKs of some games have this program' if test.profile else 'this build has no such program')
            tests.remove(test)
        programs = sorted(programs & known)
        started = time.monotonic()
        # -k 0: one program that does not compile must not hide the results of the others; its own test fails below
        code = subprocess.run([ninja, '-C', str(build), '-j', str(args.jobs), '-k', '0', *programs]).returncode
        print(f'suite: built {len(programs)} programs in {time.monotonic() - started:.0f} s' + ('' if code == 0 else ', with errors'), flush=True)

    if args.sanitized:
        asan, ubsan = instrumented(build / 'libps2runtime.a')
        print(f'suite: compiler flags "{cached(build, "CMAKE_CXX_FLAGS")}"; the engine library names {asan} checks of ASan and {ubsan} of UBSan')
        wrong = find_planted_faults(names, logs)
        if not asan or not ubsan:
            wrong = ', '.join(filter(None, ['the engine library was compiled without them', wrong]))
        print(f'{"FAIL" if wrong else "ok  "}  the sanitizers report the faults made on purpose' + (f': {wrong}' if wrong else ''), flush=True)
        if wrong:
            return 1
    failed, times, places = [], [], {}

    def report(result):
        test, why, seconds, log = result
        if isinstance(why, Skip):
            skip(test, why)
            return
        if test.sanitized and (found := reports(text := findings(log))):
            why = ', '.join(filter(None, [why, f'{len(found)} findings of the sanitizers']))
            for line in found:
                places.setdefault(line.split(': runtime error: ')[0] if ': runtime error: ' in line else re.sub(r'==\d+==|0x[0-9a-f]+', '', line), [line]).append(test.name)
            print('\n'.join('     ! ' + line for line in found[:40] + text.splitlines()[:40]))
        times.append((seconds, test.name))
        print(f'{"FAIL" if why else "ok  "} {seconds:7.1f} s  {test.name}' + (f': {why}' if why else ''), flush=True)
        text = log.read_text(encoding='utf-8', errors='replace').splitlines() if log.is_file() else []
        for line in [line for line in text if line.startswith('note: ')][:10]:  # what a test wants to have seen even when it passes, such as its times
            print('     | ' + line, flush=True)
        if why:
            failed.append((test, why))
            print('\n'.join('     | ' + line for line in reasons(text[:-40]) + text[-40:]), flush=True)

    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        # the ones with the longest limit first, so that none of them runs on by itself at the end
        order = sorted((t for t in tests if not t.alone), key=lambda t: -t.seconds)
        for done in concurrent.futures.as_completed([pool.submit(run, t, names, logs) for t in order]):
            report(done.result())
    for test in tests:
        if test.alone:
            report(run(test, names, logs))

    print('longest: ' + ', '.join(f'{text} {seconds:.0f} s' for seconds, text in sorted(times, reverse=True)[:8]))
    if places:
        print(f'suite: {len(places)} places the sanitizers object to, with the number of tests that get there:')
        for line, *where in sorted(places.values(), key=lambda p: -len(p)):
            print(f'  {len(where):3} {line[:260]}   [{where[0]}]')
    for test, why in skipped:
        print(f'SKIPPED {test.name}: {why}')
    for test, why in failed:
        print(f'FAILED  {test.name}: {why}')
    passed = len(times) - len(failed)
    print(f'suite: {passed + len(failed) + len(skipped)} tests, {passed} passed, {len(failed)} failed, {len(skipped)} skipped' + ('' if code == 0 else '; the build had errors'))
    return 1 if failed or code else 0


if __name__ == '__main__':
    sys.exit(main())
