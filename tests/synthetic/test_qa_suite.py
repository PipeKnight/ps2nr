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
    def run_script(self, body, seconds=30, words=''):
        test = suite.Test(f'push @seconds={seconds} {words} tests/x.py', 1)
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
        self.assertEqual(self.run_script('print("fine")'), ('', 'fine\n'))
        self.assertEqual(self.run_script('raise SystemExit(77)')[0], 'ended with 77')
        self.assertIn('ended with', self.run_script('import os; os.abort()')[0])

    def test_a_failed_check_keeps_what_it_said(self):
        log = ['ok   a', 'FAIL b', 'why', 'ok   c', 'noise'] + ['FAIL d'] + ['line'] * 30
        self.assertEqual(suite.reasons(log), ['FAIL b', 'why', 'FAIL d'] + ['line'] * 20)
        self.assertEqual(suite.reasons(['FAIL x'] * 30), ['FAIL x'] * 10)

    def test_a_skip_needs_leave_and_a_reason(self):
        says = 'print("SKIP: no room for 6x"); raise SystemExit(77)'
        allowed = self.run_script(says, words='@may-skip')[0]
        self.assertIsInstance(allowed, suite.Skip)
        self.assertEqual(allowed, 'no room for 6x')
        for body, words in ((says, ''), ('raise SystemExit(77)', '@may-skip'), (says.replace('77', '1'), '@may-skip')):
            result = self.run_script(body, words=words)[0]
            self.assertNotIsInstance(result, suite.Skip)
            self.assertIn('ended with', result)

    def test_findings_of_the_sanitizers_count_once(self):
        text = ('ok\nruntime/src/a.cpp:3:5: runtime error: left shift of 1 by 40 places\n    #0 0x1 in main\n'
                'runtime/src/a.cpp:3:5: runtime error: left shift of 1 by 40 places\n==7==ERROR: AddressSanitizer: heap-buffer-overflow\n'
                'a sentence about a runtime error or an AddressSanitizer is none\n')
        self.assertEqual(len(suite.reports(text)), 2)

    @unittest.skipIf(os.name == 'nt', 'the stand-in is a shell script')
    def test_planted_faults_have_to_be_reported(self):
        # a stand-in for ps2sanitizertest in a build that sees everything, only one of the two faults, or nothing
        report = 'log=${ASAN_OPTIONS##*log_path=}\n'
        read = '[ "$1" != read ] || printf "ERROR: AddressSanitizer: heap-buffer-overflow\\n #0 inflate_raw\\n" > "$log.1"\n'
        overflow = '[ "$1" != overflow ] || echo "a.cpp:1:1: runtime error: signed integer overflow" > "$log.2"\n'
        for body, wrong in ((read + overflow, ()), (read, ('overflow',)), (overflow, ('read',)), ('', ('read', 'overflow'))):
            with tempfile.TemporaryDirectory() as folder:
                program = Path(folder) / 'ps2sanitizertest'
                program.write_text('#!/bin/sh\necho "$1"\n' + report + body)
                program.chmod(0o755)
                said = suite.find_planted_faults({'bin': folder}, Path(folder) / 'logs')
                self.assertEqual([w for w in ('none', 'read', 'overflow') if f'{w}: ' in said], list(wrong), said)

    def test_a_hanging_test_is_stopped(self):
        self.assertIn('limit', self.run_script('import time; time.sleep(60)', seconds=1)[0])


if __name__ == '__main__':
    unittest.main()
