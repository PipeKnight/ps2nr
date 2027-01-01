"""What is left when the program crashes: the log file beside the memory card. No game, no screen.

    python tests/crash_report.py <ps2run of a made-up game>

The program fails on purpose (PS2_CRASH_TEST), in three threads and in different ways. Each time the log has to say what happened, in which
thread and how far the game was. The player's home folder must not stand in it, because logs are posted in public. And the next start works."""
import os
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

program = os.path.abspath(sys.argv[1])
NAME = "Somebody Example"
failed = 0
if os.name == "nt":
    import ctypes
    ctypes.windll.kernel32.SetErrorMode(0x0003)  # the programs started here inherit it: no box of the system about the crash


def check(ok, what, more=""):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else more, flush=True)


def start(home, crash=None):
    """The exit code, what went to stderr, and the log files that are there afterwards, oldest first"""
    env = {k: v for k, v in os.environ.items() if not k.startswith(("PS2_", "SDL_"))}
    env.update(HOME=str(home), USERPROFILE=str(home), SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", PS2_GS="soft", PS2_LOG_COPY="1")
    if crash:
        env["PS2_CRASH_TEST"] = crash
    run = subprocess.run([program, str(home / "game" / "made-up.elf"), "--memcard", str(home / "game" / "card.ps2"), "--frames", "3", "--no-record"],
                         env=env, cwd=home, stdin=subprocess.DEVNULL, capture_output=True, timeout=120)
    return run.returncode, run.stderr.decode("utf-8", "replace"), sorted((home / "game" / "logs").glob("ps2run_*.log"))


def one(crash, thread, words=""):
    with tempfile.TemporaryDirectory(prefix="crash ", ignore_cleanup_errors=True) as temp:
        home = Path(temp).resolve() / NAME
        (home / "game").mkdir(parents=True)
        elf = bytearray(0x108)  # jr ra, nop: the program of tests/made_up_game.py
        elf[:7] = b"\x7fELF\x01\x01\x01"
        struct.pack_into("<HHIIIIIHHHHHH", elf, 16, 2, 8, 1, 0x100000, 52, 0, 0, 52, 32, 1, 40, 0, 0)
        struct.pack_into("<8I", elf, 52, 1, 0x100, 0x100000, 0, 8, 8, 5, 4)
        struct.pack_into("<2I", elf, 0x100, 0x03E00008, 0)
        (home / "game" / "made-up.elf").write_bytes(elf)
        if not crash:
            return start(home)[0]
        code, said, logs = start(home, crash)
        text = logs[0].read_text(encoding="utf-8", errors="replace") if logs else ""
        lines = [line for line in text.splitlines() if line.startswith("[crash]")]
        check(code not in (NORMAL, 3) and len(logs) == 1, f"{crash}: the program ends with an error and leaves one log", f"(3 says that the game is already running) exit code {code}, {len(logs)} logs\n{said[-800:]}")
        check(any(line.startswith("[crash] the program ") for line in lines), "  it says that the program crashed", text[-1500:])
        check(any(line.startswith("[crash] thread: " + thread) for line in lines), "  and in which thread", "\n".join(lines) or text[-800:])
        check(any(line.startswith("[crash] game: ") for line in lines), "  and how far the game was", "\n".join(lines))
        if words:
            check(words in text, f"  and why: {words}", "\n".join(lines))
        check(NAME not in text and ("~" in text or thread == "log copy"), "  without the player's folder", "\n".join(line for line in text.splitlines() if NAME in line)[:800])
        code, said, logs = start(home)
        check(code == NORMAL and len(logs) == 2, "  the next start works", f"exit code {code}, {len(logs)} logs\n{said[-800:]}")
        check("another run" not in said and "[crash]" not in logs[-1].read_text(encoding="utf-8", errors="replace"), "  has the card, and a log of its own", said[-800:])


NORMAL = one(None, "")
check(0 <= NORMAL < 100, "without a fault it ends normally", f"exit code {NORMAL}")
one("main:access", "main (window)")
one("main:abort", "main (window)")
one("main:stack", "main (window)")
one("emu:access", "emulation (EE)")
one("emu:throw", "emulation (EE)", "an exception nobody caught: PS2_CRASH_TEST")
one("emu:illegal", "emulation (EE)")
one("tee:access", "log copy")  # the thread that writes the log: the last lines go into the file past it, and the ones before are lost
print(f"crash report: {failed} failed")
sys.exit(1 if failed else 0)
