"""The unseen play of a player's setup (scripts/desktop.py, vectors = "drive"). A small script takes the place of the game: it writes what the engine's log
would say, so this needs no compiler. tests/whole_setup.py does it with a real made-up game on Linux."""
import contextlib
import io
import os
from pathlib import Path
import re
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
import desktop  # noqa: E402

GAME = '''import os, sys, time
args, env, here = sys.argv[1:], os.environ, os.environ["PS2_VU_LIVE"]
frames = int(args[args.index("--frames") + 1])
with open(os.path.join(here, "asked.txt"), "a") as f:
    print(frames, env["PS2_GS"], env.get("PS2_TEST_DRAW_EVERY"), env.get("PS2_VU_PREPARE"), [a for a in args if a.count(":") > 1 and a[0].isdigit()], args[args.index("--rtc") + 1] if "--rtc" in args else None, file=f)
store = os.path.join(here, "count")
had = int(open(store).read()) if os.path.exists(store) else 0
if had: print(f"[vu-live] loaded {had} compiled vector programs from 1 files in x")
mode = env.get("PS2_MADE_UP", "")
if frames > 1:
    shown = args[args.index("--frames-dir") + 1]
    for picture in (50, 100): open(os.path.join(shown, f"frame_{picture:06}.ppm"), "w").close()
    time.sleep(2.5)  # so that the setup looks twice
    if mode == "early": sys.exit(print("[ee] stopped after 7 frames"))
    print("[vu-live] 4 new vector programs compiled in 1.0 s (0 with jump targets")
    print("[vu-live] 1 new vector programs compiled in 1.0 s (0 with jump targets")
    if mode != "forgets": open(store, "w").write(str(had + 5))
    if mode == "fails": print("[vu-live] building failed twice: no more vector programs are built")
else: print("[ee-live] loaded 3 translated code windows from 2 files in x")
print(f"[ee] stopped after {frames} frames")
'''
ROUTES = [{"pictures": 900, "presses": ["10:cross:5", "20:lx:255:40"], "clock": 17000}, {"pictures": 100, "presses": [], "clock": 5}]
failed = 0


def check(ok, what, more=""):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else f"\n{more}")


def play(folder, mode="", **environment):
    """What was said, the steps of the bar, the error, and what the game was asked"""
    build = Path(tempfile.mkdtemp(dir=folder))
    (build / "game.py").write_text(GAME)
    game = {"title": "Made-up Game", "environment": {"PS2_MADE_UP": mode, **environment}}
    bar, error, said = [], None, io.StringIO()
    with contextlib.redirect_stdout(said):
        try:
            desktop.prepare_drive(game, build, [sys.executable, "-B", str(build / "game.py")], "clang++", 3, ROUTES, lambda part, text: bar.append((part, text)))
        except RuntimeError as stopped:
            error = str(stopped)
    asked = (build / "vu/asked.txt").read_text().splitlines()
    return said.getvalue(), bar, error, asked, build


with tempfile.TemporaryDirectory(prefix="setup drive ") as folder:
    said, bar, error, asked, build = play(folder)
    check(error is None and "10 vector programs ready" in said, "two routes, and the next start finds what both compiled", f"{error}\n{said}")
    check("3 parts of the code that the game loads later" in said, "the later code is counted too", said)
    check(asked == ["900 cpu 1000000000 None ['10:cross:5', '20:lx:255:40'] 17000", "100 cpu 1000000000 None [] 5", "1 cpu 1000000000 None [] None"], "each route with its clock and its presses, and nothing is drawn", "\n".join(asked))
    parts = [part for part, _ in bar]
    check(parts == sorted(parts) and parts[0] >= 0.75 and parts[-1] <= 0.95, "the bar only goes forward", str(bar))
    check(any("picture 100 of 1000" in text for _, text in bar), "and says how far the game is", str(bar))
    check(not list(build.glob("unseen-*")), "the folders of the runs are gone")
    said, bar, error, asked, build = play(folder, PS2_TEST_DRAW_EVERY="0")
    check(error is None and all(" cpu 0 " in line for line in asked), "a game that reads its own picture can have it drawn", "\n".join(asked))
    for mode, words in ("early", "stopped early"), ("fails", "could not be compiled"), ("forgets", "the next start found"):
        said, bar, error, asked, build = play(folder, mode)
        check(error is not None and words in error and "ready" not in said, f"noticed: a game that {mode if mode != 'early' else 'stops early'}", f"{error}\n{said}")
print(f"unseen play: {failed} failed")
sys.exit(1 if failed else 0)
