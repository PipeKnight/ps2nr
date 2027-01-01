"""Full screen on X11 without a game or a screen: on a bare X server and under a window manager.

    python tests/full_screen.py <ps2fullscreentest> <ps2audiomenutest>

On a bare server SDL's own full screen leaves the window as it is and reports the size of the display all the same: the picture is cut off.
host/full_screen.hpp notices that. Needs Xvfb, and openbox for the second half."""
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

programs = [os.path.abspath(p) for p in sys.argv[1:3]]
failed = 0


def check(ok, what, more=""):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else more, flush=True)


def run(display, *command, **more):
    env = {k: v for k, v in os.environ.items() if not k.startswith(("PS2_", "SDL_", "WAYLAND_"))}
    with tempfile.TemporaryDirectory() as folder:  # keys.ini and whatever else the window writes
        env.update(DISPLAY=display, SDL_VIDEODRIVER="x11", SDL_AUDIODRIVER="dummy", PS2_PAD_NO_HARDWARE="1", PS2_KEYS=os.path.join(folder, "keys.ini"), HOME=folder, **more)
        return subprocess.run(command, env=env, cwd=folder, capture_output=True, text=True, errors="replace", timeout=60)


def sizes(display, mode):
    """The real window (host/window.cpp): its size at the start, and after F11 twice"""
    said = run(display, programs[1], mode, "wait:500", "size", "key:F11", "wait:500", "size", "key:F11", "wait:500", "size").stderr
    return re.findall(r"^size (\d+x\d+)", said, re.M), "no window manager: full screen" in said, said[-600:]


def main():
    if not shutil.which("Xvfb"):
        print("SKIP: no Xvfb")
        return 77
    read, write = os.pipe()
    server = subprocess.Popen(["Xvfb", "-displayfd", str(write), "-screen", "0", "1600x900x24", "-nolisten", "tcp"], pass_fds=(write,), stderr=subprocess.DEVNULL)
    os.close(write)
    manager = None
    try:
        with os.fdopen(read) as pipe:
            display = ":" + pipe.readline().strip()  # empty when the server ended instead
        if display == ":":
            check(False, "Xvfb starts")
            return 1
        check(run(display, programs[0], "ask").returncode == 1, "a bare server has no window manager")
        bare = run(display, programs[0])
        check(bare.returncode == 0, "bare server: SDL and X agree about the size", bare.stdout + bare.stderr)
        without = run(display, programs[0], PS2_FULLSCREEN_GUARD="0")
        check(without.returncode == 1 and "WRONG" in without.stdout, "and they do not with SDL's own full screen, so this test can see the fault", without.stdout + without.stderr)
        for mode, want in (("window", ["960x720", "1600x900", "960x720"]), ("fullscreen", ["1600x900", "960x720", "1600x900"])):
            got, guarded, said = sizes(display, mode)
            check(got == want and guarded, f"bare server, the player's window starts as {mode}: {' '.join(got)}", said)
        if not shutil.which("openbox"):
            print("SKIP: no openbox, so nothing is known about full screen under a window manager")
            return 77 if not failed else 1
        manager = subprocess.Popen(["openbox", "--sm-disable"], env=dict(os.environ, DISPLAY=display), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        until = time.time() + 20
        while (there := run(display, programs[0], "ask").returncode) == 1 and time.time() < until:
            time.sleep(0.2)
        check(there == 0, "the window manager is found")
        managed = run(display, programs[0])
        check(managed.returncode == 0 and "borderless" not in managed.stderr, "window manager: SDL's own full screen is used, and the sizes agree", managed.stdout + managed.stderr)
        got, guarded, said = sizes(display, "fullscreen")
        check(got == ["1600x900", "960x720", "1600x900"] and not guarded, f"window manager, the player's window starts as fullscreen: {' '.join(got)}", said)
    finally:
        for p in (manager, server):
            if p:
                p.terminate()
                p.wait(20)
    print(f"full screen: {failed} failed")
    return 1 if failed else 0


sys.exit(main())
