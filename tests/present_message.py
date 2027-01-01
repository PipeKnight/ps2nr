"""Windows: the thread that shows the pictures sends the window a message, and the window's thread answers while it waits for it. No game.

    python tests/present_message.py <ps2run of a made-up game>

A real window on Direct3D 12, drawn by Microsoft's software device. PS2_TEST_PRESENT_MESSAGE=1 sends a message before every picture, as a driver
may do. If the window's thread only waited for the helper, both would wait for ever."""
import os
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

program = os.path.abspath(sys.argv[1])
FRAMES = 200
failed = 0
with tempfile.TemporaryDirectory(prefix="present message ", ignore_cleanup_errors=True) as temp:
    folder = Path(temp)
    elf = bytearray(0x108)  # jr ra, nop: the program of tests/made_up_game.py
    elf[:7] = b"\x7fELF\x01\x01\x01"
    struct.pack_into("<HHIIIIIHHHHHH", elf, 16, 2, 8, 1, 0x100000, 52, 0, 0, 52, 32, 1, 40, 0, 0)
    struct.pack_into("<8I", elf, 52, 1, 0x100, 0x100000, 0, 8, 8, 5, 4)
    struct.pack_into("<2I", elf, 0x100, 0x03E00008, 0)
    (folder / "made-up.elf").write_bytes(elf)
    for what, more in (("without the helpers", {}), ("with both", {"PS2_TILE_THREAD": "1", "PS2_GPU_SUBMIT_THREAD": "1"}),
                       ("with both, each job up to 3 ms late", {"PS2_TILE_THREAD": "1", "PS2_GPU_SUBMIT_THREAD": "1", "PS2_TEST_SUBMIT_DELAY": "3000"})):
        env = {k: v for k, v in os.environ.items() if not k.startswith(("PS2_", "SDL_"))}
        env.update(SDL_AUDIODRIVER="dummy", PS2_PAD_NO_HARDWARE="1", PS2_KEYS=str(folder / "keys.ini"), PS2_GPU_BACKEND="dx12", PS2_GPU_SOFTWARE_ADAPTER="1",
                   PS2_TEST_PRESENT_MESSAGE="1", PS2_NO_LIMIT="1", PS2_AUTO_SCALE="0", **more)
        began = time.monotonic()
        try:
            run = subprocess.run([program, str(folder / "made-up.elf"), "--window", "--frames", str(FRAMES), "--no-record", "--memcard", str(folder / "card.ps2")],
                                 env=env, cwd=folder, stdin=subprocess.DEVNULL, capture_output=True, timeout=180)
            code, said = run.returncode, run.stderr
        except subprocess.TimeoutExpired as late:
            code, said = "none, stopped after 180 s", late.stderr or b""
        said = said.decode("utf-8", "replace")
        answered = "the window answered the submit thread" in said
        good = code == 0 and " on Direct3D 12" in said and answered == ("PS2_GPU_SUBMIT_THREAD" in more)
        failed += not good
        print("ok  " if good else "FAIL", f"{what}: exit code {code}, {time.monotonic() - began:.0f} s", "" if good else said[-2500:], flush=True)
print(f"present message: {failed} failed")
sys.exit(1 if failed else 0)
