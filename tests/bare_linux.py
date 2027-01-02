"""The setup on a Linux without any build tools, such as SteamOS: the package fetches its own set, compiles a made-up game with it, and the game plays.

    python tests/bare_linux.py

For a container that has only Python and Git (.github/workflows/ci.yml, bare-linux). It downloads about 400 MB, the same that a player's computer does."""
import ctypes
import os
import shutil
import sys
import time

import whole_setup as whole


def main():
    here = [name for name in ("clang++", "clang", "gcc", "cmake", "ninja", "ar") if shutil.which(name)]
    try:
        ctypes.CDLL("libSDL2-2.0.so.0")
        here.append("SDL2")
    except OSError:
        pass
    if here:
        sys.exit(f"bare Linux: this system has {', '.join(here)}, so the test would show nothing")
    began = time.monotonic()
    package = whole.packages()
    if whole.failed:
        return
    data = whole.WORK / "player's data"
    env = {k: v for k, v in os.environ.items() if not k.startswith(("PS2_", "MADE_UP"))}
    env.update(MADE_UP_DATA=str(data), SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    start, disc = package / "MadeupGameRecomp-Linux-x64/AppRun", whole.image("right", "SLES_000.00")
    code, out = whole.run(start, "--prepare", "--disc", disc, env=env)
    whole.check(code == 0 and "Not on this system: Clang" in out and "Build tools installed" in out, "the tools are fetched, and the game is compiled with them", out[-8000:])
    if code:
        return
    print(f"    {time.monotonic() - began:.0f} s with the downloads")
    whole.check("3 vector programs ready" in out, "its vector programs too", out[-3000:])
    shown = [float(line.split()[1]) for line in out.splitlines() if line.startswith("progress ")]
    whole.check(shown == sorted(shown) and shown[-1] == 1, "the bar never goes back", str(shown))
    code, out = whole.run(start, "--prepare", "--disc", disc, env=env)
    whole.check(code == 0 and "Using the finished game" in out and "Downloading" not in out, "the next start takes nothing from the internet", out[-3000:])
    code, out = whole.run(start, "--direct", "--disc", disc, "--api", "software", "--frames", "30", env=env, timeout=300)
    played = sorted((data / "logs").glob("game-*.log"))
    text = played[-1].read_text(encoding="utf-8", errors="replace") if played else ""
    whole.check(code == 0 and "stopped after 30 frames" in text, "the game plays 30 pictures", out + text[-3000:])
    shutil.rmtree(whole.WORK, ignore_errors=True)


if __name__ == "__main__":
    main()
    print(f"bare Linux: {whole.failed} failed")
    sys.exit(1 if whole.failed else 0)
