"""The end of an unseen run waits for the vector compiler as long as it makes progress. A stand-in compiler is slow or hangs; no game data.

    python tests/slow_compiler.py <ps2vulivetest>

One batch of eight files takes longer than the limit, but no file does: it must be waited for. A compiler that hangs must be given up."""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

program = os.path.abspath(sys.argv[1])
LIMIT, failed = 4, 0


def check(ok, what, more):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else more, flush=True)


def run(seconds_a_file):
    """How long drain() waited, and the log"""
    env = {k: v for k, v in os.environ.items() if not k.startswith("PS2_")}
    env.update(PS2_VU_CXX=program, PS2_TEST_STAND_IN=str(seconds_a_file), PS2_VU_LIVE_DRAIN_SECONDS=str(LIMIT), PS2_VU_LIVE_JOBS="1",
               PS2_VU_LIVE_CHUNK="64", PS2_VU_LIVE_FIRST_CHUNK="64", PS2_VU_LIVE_DELAY_MS="500")
    with tempfile.TemporaryDirectory(prefix="slow compiler ", ignore_cleanup_errors=True) as folder:
        log = Path(folder, "log.txt")
        with log.open("wb") as out:
            done = subprocess.run([program, "slow", folder], env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=out, timeout=100)
        said = log.read_text(encoding="utf-8", errors="replace")
    waited = re.search(rb"waited ([\d.]+) s", done.stdout)
    return float(waited[1]) if waited else -1, f"exit code {done.returncode}, {done.stdout!r}\n{said}"


waited, said = run(0.7)
check(waited > LIMIT + 1, "a slow compiler gets longer than the limit altogether", said)
check("timed out" not in said and "the linker stopped with code 3" in said, "until all its files are done", said)
waited, said = run(40)
check(LIMIT - 1 < waited < 30 and "timed out waiting for the vector compiler" in said, "one that hangs is given up", f"{waited} s\n{said}")
print(f"slow compiler: {failed} failed")
sys.exit(1 if failed else 0)
