"""The list of tests (tests/suite.txt) and its runner, without a build."""
import os
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tests'))
import suite  # noqa: E402


class SuiteTests(unittest.TestCase):
    def run_script(self, body, seconds=30):
        test = suite.Test(f'push @seconds={seconds} tests/x.py', 1)
        with tempfile.TemporaryDirectory() as folder:
            script = Path(folder) / 'x.py'
            script.write_text(body, encoding='utf-8')
            test.words = [str(script)]
            test.script = str(script)
            result = suite.run(test, {}, Path(folder) / 'logs')
            return result[1], result[3].read_text(encoding='utf-8')

    @unittest.skipIf((ROOT / 'PIPEKNIGHT').is_file(), 'an exported SDK also has the tests of its profile')
    def test_every_test_is_listed(self):
        self.assertEqual(suite.missing(), ([], []))

    def test_words_of_a_line(self):
        test = suite.read_list('# note\n\nnightly A=1 @alone @seconds=9 ps2x --y {bin}/ps2z  # why\n')[0]
        self.assertEqual((test.group, test.env, test.alone, test.seconds), ('nightly', {'A': '1'}, True, 9))
        self.assertEqual((test.text, test.programs()), ('ps2x --y {bin}/ps2z', ['ps2x', 'ps2z']))
        self.assertEqual(suite.read_list('push @alone PS2_A=1 ps2x')[0].name, 'PS2_A=1 ps2x')
        self.assertEqual(suite.read_list('push @alone ps2x')[0].name, 'ps2x')
        self.assertTrue(suite.read_list('card @profile @needs=no/such/file ps2x')[0].profile)
        linux = 'edit_cache: phony\nps2x: CXX_EXECUTABLE_LINKER__ps2x_Release\nlibps2runtime.a: CXX_STATIC\nps2runtime: phony\n'
        windows = 'ps2x.exe: CXX_EXECUTABLE_LINKER__ps2x_Release\nps2x: phony\nC:/a/build.ninja: RERUN_CMAKE\n'
        self.assertLessEqual({'ps2x', 'ps2runtime'}, suite.targets_in(linux))
        self.assertIn('ps2x', suite.targets_in(windows))
        self.assertNotIn('ps2y', suite.targets_in(linux + windows))
        for bad in ('push', 'sometimes ps2x', 'push @never ps2x'):
            with self.assertRaises(ValueError):
                suite.read_list(bad)

    def test_only_zero_passes(self):
        self.assertEqual(self.run_script('print("fine")'), ('', 'fine\n'.replace('\n', os.linesep) if os.name == 'nt' else 'fine\n'))
        self.assertEqual(self.run_script('raise SystemExit(77)')[0], 'ended with 77')
        self.assertIn('ended with', self.run_script('import os; os.abort()')[0])

    def test_a_hanging_test_is_stopped(self):
        self.assertIn('limit', self.run_script('import time; time.sleep(60)', seconds=1)[0])


if __name__ == '__main__':
    unittest.main()
