"""A second start while the game runs: it waits a moment, says so and ends with 3, before a window opens. No game, no screen.

    python tests/second_start.py <ps2run of a made-up game>

The test holds the lock of the memory card as another run would."""
import os
import struct
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

program = os.path.abspath(sys.argv[1])
failed = 0


def check(ok, what, more=""):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else more, flush=True)


def hold(path):
    """Takes the lock file as ps2::os::FileLock does; returns what lets go of it"""
    if os.name == "nt":
        import ctypes
        from ctypes import wintypes
        kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel.CreateFileW.restype = wintypes.HANDLE
        kernel.CreateFileW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, wintypes.LPVOID, wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE]
        kernel.CloseHandle.argtypes = [wintypes.HANDLE]
        handle = kernel.CreateFileW(str(path), 0xC0000000, 0, None, 4, 0x80, None)  # read and write, shared with nobody, OPEN_ALWAYS
        if handle == wintypes.HANDLE(-1).value:
            raise ctypes.WinError(ctypes.get_last_error())
        return lambda: kernel.CloseHandle(handle)
    import fcntl
    file = open(path, "w")
    fcntl.flock(file, fcntl.LOCK_EX | fcntl.LOCK_NB)
    return file.close


def start(folder, card, *options, **more):
    """Exit code (None: it was still running after 25 s), log, seconds"""
    env = {k: v for k, v in os.environ.items() if not k.startswith(("PS2_", "SDL_"))}
    env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", PS2_GS="soft", PS2_PAD_NO_HARDWARE="1", PS2_KEYS=str(folder / "keys.ini"), **more)
    began = time.monotonic()
    try:
        run = subprocess.run([program, str(folder / "made-up.elf"), *options, "--memcard", str(card), "--frames", "3", "--no-record"], env=env, cwd=folder,
                             stdin=subprocess.DEVNULL, capture_output=True, timeout=25)
        code, said = run.returncode, run.stderr
    except subprocess.TimeoutExpired as late:
        code, said = None, late.stderr or b""
    return code, said.decode("utf-8", "replace"), time.monotonic() - began


with tempfile.TemporaryDirectory(prefix="second start ", ignore_cleanup_errors=True) as temp:
    folder = Path(temp)
    elf = bytearray(0x108)  # jr ra, nop: the program of tests/made_up_game.py
    elf[:7] = b"\x7fELF\x01\x01\x01"
    struct.pack_into("<HHIIIIIHHHHHH", elf, 16, 2, 8, 1, 0x100000, 52, 0, 0, 52, 32, 1, 40, 0, 0)
    struct.pack_into("<8I", elf, 52, 1, 0x100, 0x100000, 0, 8, 8, 5, 4)
    struct.pack_into("<2I", elf, 0x100, 0x03E00008, 0)
    (folder / "made-up.elf").write_bytes(elf)
    card = folder / "card.ps2"
    opened, refused = "[video] requested", "already running"

    code, said, _ = start(folder, card, "--window")
    check(code != 3 and opened in said and refused not in said, "alone, the window opens", said[-500:])

    let_go = hold(folder / "card.ps2.lock")
    code, said, seconds = start(folder, card, "--window")
    check(code == 3 and refused in said and opened not in said, "while another run has the card: exit code 3, and no window", f"{code}: {said[-500:]}")
    check(seconds >= 5, "after waiting for the other run to end", f"{seconds:.1f} s")
    code, said, _ = start(folder, folder / "other.ps2", "--window")
    check(code != 3 and opened in said, "another card: it starts", said[-500:])
    code, said, _ = start(folder, card, "--window", PS2_SECOND_START="1")
    check(code != 3 and opened in said, "PS2_SECOND_START=1: it starts without the card", said[-500:])
    code, said, _ = start(folder, card)
    check(code != 3 and refused not in said, "without a window nothing is refused", said[-500:])
    threading.Timer(2, let_go).start()
    code, said, _ = start(folder, card, "--window")
    check(code != 3 and "waiting for it to end" in said and opened in said, "the other run ends in time: it goes on by itself", f"{code}: {said[-500:]}")
print(f"second start: {failed} failed")
sys.exit(1 if failed else 0)
