"""A slow setup step gets as long as it needs, and one that stands still ends after an hour (scripts/patience.py). Made-up programs and a made-up clock."""
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import patience  # noqa: E402

failed = 0


def check(ok, what):
    global failed
    failed += not ok
    print('ok  ' if ok else 'FAIL', what)


class Part:
    """A program that runs for `seconds`; every wait(1) is one of them. on_second is called with the second."""
    args = ['a game']

    def __init__(self, seconds, on_second=lambda second: None):
        self.seconds, self.second, self.on_second = seconds, 0, on_second

    def wait(self, timeout):
        assert timeout == 1
        self.second += 1
        self.on_second(self.second)
        if self.second >= self.seconds:
            return 7
        raise subprocess.TimeoutExpired(self.args, timeout)


def run(part, **options):
    """The exit code, or 'given up', and the second it happened"""
    try:
        return patience.wait(part, **options), part.second
    except subprocess.TimeoutExpired:
        return 'given up', part.second


part = Part(20000)
check(run(part, look=lambda: part.second // 3500) == (7, 20000), 'a picture every 3,500 seconds: five and a half hours are not too long')
part = Part(20000)
code, second = run(part, look=lambda: min(part.second, 9000) // 100)
check(code == 'given up' and 12600 <= second <= 12602, 'after its last picture it is given up an hour later')
code, second = run(Part(20000))
check(code == 'given up' and 3600 <= second <= 3602, 'a program that shows nothing is given up after an hour')
with tempfile.TemporaryFile() as log:
    def write(second):
        if second % 3000 == 0:
            log.write(b'a line\n')
            log.flush()
    check(run(Part(20000, write), log=log) == (7, 20000), 'lines in the log are enough')
clock = [0.0]
with mock.patch.object(time, 'monotonic', lambda: clock[0]), mock.patch.object(time, 'time', lambda: clock[0]):
    def sleep(second):
        clock[0] += 8 * 3600 if second == 100 else 1
    check(run(Part(200, sleep)) == (7, 200), 'eight hours asleep are not eight hours of waiting')
with subprocess.Popen([sys.executable, '-c', 'import sys; sys.exit(5)'], stdin=subprocess.DEVNULL) as real:
    check(patience.wait(real) == 5, 'the exit code of a real program')
with subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(60)'], stdin=subprocess.DEVNULL) as real:
    try:
        patience.wait(real, quiet=2)
        given_up = False
    except subprocess.TimeoutExpired:
        given_up = real.poll() is None
    real.kill()
    check(given_up, 'a real one that hangs is given up, and left for the caller to end')
print(f'patience: {failed} failed')
sys.exit(1 if failed else 0)
