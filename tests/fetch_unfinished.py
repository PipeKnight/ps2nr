#!/usr/bin/env python3
"""scripts/fetch_lib.sh: a library folder gets its name only when it is complete, whatever happens on the way. Nothing is downloaded: the
"downloads" are small zips saved by hand in downloads/, and curl is a stand-in that notes when it is asked. python tests/fetch_unfinished.py"""
import hashlib
import io
import os
import shutil
import signal
import subprocess
import tempfile
import time
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BASH = shutil.which('bash')


class FetchTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix='ps2-fetch-')
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name) / 'Games of José' / 'version 1'
        self.bin = Path(temp.name) / 'bin'
        self.libs = self.root / 'third_party'
        self.bin.mkdir()
        (self.root / 'downloads').mkdir(parents=True)
        shutil.copytree(ROOT / 'scripts', self.root / 'scripts')
        self.tool('curl', 'echo asked >> "$(dirname "$0")/curl.log"\nexit 1\n')

    def tool(self, name, body):
        (self.bin / name).write_text('#!/bin/bash\n' + body, encoding='utf-8', newline='\n')
        (self.bin / name).chmod(0o755)

    def package(self, version, broken=False, folder=None):
        """SDL2's development package in small, saved by hand; returns what fetch_sdl2.sh has to be told."""
        data = io.BytesIO()
        with zipfile.ZipFile(data, 'w') as z:
            for i in range(40):
                z.writestr(f'SDL2-{version}/x86_64-w64-mingw32/include/{i}.h', version)
            z.writestr(f'SDL2-{version}/x86_64-w64-mingw32/lib/libSDL2.dll.a', version)
        data = data.getvalue()[:900 if broken else None]
        folder = folder or self.root / 'downloads'
        folder.mkdir(exist_ok=True)
        (folder / f'SDL2-devel-{version}-mingw.zip').write_bytes(data)
        return [version, hashlib.sha256(data).hexdigest()]

    def start(self, args, **env):
        path = str(self.bin) + os.pathsep + os.environ['PATH']
        return subprocess.Popen([BASH, (self.root / 'scripts/fetch_sdl2.sh').as_posix(), *args], text=True, encoding='utf-8', stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, env={**os.environ, 'PATH': path, **env}, start_new_session=os.name != 'nt')

    def fetch(self, args, **env):
        run = self.start(args, **env)
        said = run.communicate(timeout=120)[0]
        return run.returncode, said

    def installed(self):
        """The version of a complete folder, None without a folder; a folder with less in it is a failure."""
        folder = self.libs / 'sdl2'
        if not folder.exists():
            return None
        names = sorted(p.relative_to(folder).as_posix() for p in folder.rglob('*') if p.is_file())
        self.assertEqual(names, sorted([f'include/{i}.h' for i in range(40)] + ['lib/libSDL2.dll.a']))
        versions = {p.read_text() for p in folder.rglob('*') if p.is_file()}
        self.assertEqual(len(versions), 1)
        return versions.pop()

    def left_over(self):
        return [p.name for p in self.libs.iterdir() if p.is_dir() and p.name != 'sdl2']

    def test_complete(self):
        code, said = self.fetch(self.package('1.0'))
        self.assertEqual((code, self.installed(), self.left_over()), (0, '1.0', []), said)

    def test_a_broken_package_changes_nothing(self):
        broken = self.package('2.0', broken=True)
        self.assertNotEqual(self.fetch(broken)[0], 0)
        self.assertIsNone(self.installed())
        self.assertEqual(self.fetch(self.package('1.0'))[0], 0)
        self.assertNotEqual(self.fetch(broken)[0], 0)
        self.assertEqual(self.installed(), '1.0')  # what was there still is
        code, said = self.fetch(self.package('3.0'))
        self.assertEqual((code, self.installed(), self.left_over()), (0, '3.0', []), said)

    @unittest.skipIf(os.name == 'nt', 'ends a whole group of processes')
    def test_closed_while_unpacking(self):
        self.tool('unzip', f'"{shutil.which("python3")}" -I -m zipfile -e "$3" "$5"\nrm "$5"/SDL2-*/x86_64-w64-mingw32/include/1?.h\n: > "$(dirname "$0")/half"\nsleep 60\n')
        args = self.package('1.0')
        run = self.start(args)
        end = time.monotonic() + 60
        while not (self.bin / 'half').exists() and time.monotonic() < end:
            time.sleep(0.01)
        os.killpg(run.pid, signal.SIGKILL)
        run.communicate()
        self.assertTrue((self.bin / 'half').exists())
        self.assertIsNone(self.installed())
        self.assertEqual(len(self.left_over()), 1)
        (self.bin / 'unzip').unlink()
        code, said = self.fetch(args)
        self.assertEqual((code, self.installed(), self.left_over()), (0, '1.0', []), said)

    def test_two_at_once(self):
        args = self.package('1.0')
        runs = [self.start(args) for _ in range(4)]
        said = [run.communicate(timeout=120)[0] for run in runs]
        self.assertEqual([run.returncode for run in runs], [0] * 4, said)
        self.assertEqual((self.installed(), self.left_over()), ('1.0', []), said)

    def test_a_kept_download_is_used_again(self):
        kept = self.root.parent / 'downloads'
        args = self.package('1.0', folder=kept)
        code, said = self.fetch(args, PS2_KEEP_DOWNLOADS='1')
        self.assertEqual((code, self.installed()), (0, '1.0'), said)
        self.assertFalse((self.bin / 'curl.log').exists())
        shutil.rmtree(self.libs / 'sdl2')
        self.assertNotEqual(self.fetch(args)[0], 0)  # only on request
        (kept / 'SDL2-devel-1.0-mingw.zip').write_bytes(b'damaged')
        self.assertNotEqual(self.fetch(args, PS2_KEEP_DOWNLOADS='1')[0], 0)
        self.assertIsNone(self.installed())

    def test_a_download_is_kept(self):
        args = self.package('1.0', folder=self.root / 'server')
        self.tool('curl', 'while [ $# -gt 0 ]; do case "$1" in -o) out=$2 ;; esac; last=$1; shift; done\ncp "../../server/${last##*/}" "$out"\n')
        code, said = self.fetch(args, PS2_KEEP_DOWNLOADS='1')
        self.assertEqual((code, self.installed()), (0, '1.0'), said)
        self.assertEqual([p.name for p in (self.root.parent / 'downloads').iterdir()], ['SDL2-devel-1.0-mingw.zip'])


if __name__ == '__main__':
    unittest.main()
