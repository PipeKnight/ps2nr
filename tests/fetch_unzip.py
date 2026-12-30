#!/usr/bin/env python3
"""scripts/fetch_lib.sh, fetch_unzip: a zip is unpacked with unzip, and without it by Windows' own tar.exe, even when a GNU tar that cannot read a zip
comes first on the PATH (Git Bash). Nothing is downloaded. python tests/fetch_unzip.py"""
import os
import shutil
import subprocess
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BASH = shutil.which('bash')


class UnzipTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix='ps2-unzip-')
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.bin, self.work = self.root / 'bin', self.root / "Jos\u00e9 \u0141 \u0416's"
        self.bin.mkdir()
        self.work.mkdir()
        with zipfile.ZipFile(self.work / 'a.zip', 'w') as z:
            z.writestr('inner/file.txt', 'content')

    def tool(self, path, body):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text('#!' + Path(BASH).as_posix() + '\n' + body, encoding='utf-8')
        path.chmod(0o755)

    def unpack(self, *into, **env):
        for name in ('mkdir',):
            if not (self.bin / name).exists():
                (self.bin / name).symlink_to(shutil.which(name))
        full = {'PATH': str(self.bin), **env}
        return subprocess.run([BASH, '-c', '. "$1/scripts/fetch_lib.sh"; shift; fetch_unzip "$@"', 'x', str(ROOT), str(self.work), 'a.zip', *into],
                              env=full, text=True, capture_output=True)

    @unittest.skipIf(os.name == 'nt', 'uses stand-ins for the programs')
    def test_unzip_comes_first(self):
        self.tool(self.bin / 'unzip', 'echo "unzip $*"\n')
        self.assertEqual(self.unpack('out').stdout, 'unzip -o -q a.zip -d out\n')

    @unittest.skipIf(os.name == 'nt', 'uses stand-ins for the programs')
    def test_windows_tar_before_the_one_on_the_path(self):
        self.tool(self.bin / 'tar', 'echo "tar: This does not look like a tar archive" >&2\nexit 2\n')
        self.assertNotEqual(self.unpack().returncode, 0)
        self.tool(self.root / 'Windows/System32/tar.exe', 'echo "windows $*"\n')
        done = self.unpack(SYSTEMROOT=str(self.root / 'Windows'))
        self.assertEqual((done.returncode, done.stdout), (0, 'windows -xmf a.zip -C .\n'))

    @unittest.skipUnless(os.name == 'nt', 'needs Windows')
    def test_real_zip_without_unzip(self):
        script = 'command() { [ "$2" != unzip ] || return 1; builtin command "$@"; }; . "$1/scripts/fetch_lib.sh"; fetch_unzip "$2" a.zip out'
        done = subprocess.run([BASH, '-c', script, 'x', ROOT.as_posix(), self.work.as_posix()], text=True, capture_output=True)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertEqual((self.work / 'out/inner/file.txt').read_text(), 'content')


if __name__ == '__main__':
    unittest.main()
