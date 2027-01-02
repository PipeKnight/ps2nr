"""The settings of the start window are ones the game has, and the engine understands each of them.

    python tests/start_settings.py [<ps2audiomenutest>]

Without a program: the list for this source, and for made-up ones with less and with more. With it: for each choice a keys.ini as the start window
leaves it before the first start. The engine has to take it without a complaint, keep the choice and add the rest of the file. No game, no screen."""
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import start_settings as kit

MARK = "# written by the app before the first start"
failed = 0


def check(ok, what, more=""):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else more, flush=True)


known = kit.settings((ROOT / "scripts/start_settings.toml").read_text(encoding="utf-8"))
here = kit.rows(ROOT, known)
settings = {}
for kind, *rest in here:
    if kind == "setting":
        settings[rest[0]] = []
    elif kind == "choice":
        settings[list(settings)[-1]].append(rest[0])
check(all(len(values) > 1 for values in settings.values()) and settings, "this source has settings to choose", str(here))
check("scale" in settings and not {"fullscreen", "display"} <= set(settings), "the resolution is one of them, and the display stands there once at most", str(list(settings)))
check(f'AppMark = "{MARK}"' in (ROOT / "scripts/StartWindow.cs").read_text(encoding="utf-8") and f'kAppMark = "{MARK}"' in (ROOT / "host/keymap.hpp").read_text(encoding="utf-8"),
      "window and engine have the same mark for a file from before the first start")

if len(sys.argv) < 2:
    with tempfile.TemporaryDirectory() as temp:
        check(kit.rows(temp, known) == [], "nothing is offered for a source that has nothing")
        for file, text in {tuple(s["found"]) for s in known}:
            path = Path(temp, file)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text((path.read_text(encoding="utf-8") if path.exists() else "") + text + "\n", encoding="utf-8")
        without = kit.rows(temp, known)
        check(len([r for r in without if r[0] == "setting"]) == len(known) and ("choice", "wide") not in [r[:2] for r in without], "without a camera adapter no wide camera")
        Path(temp, "runtime/include/ps2").mkdir(parents=True, exist_ok=True)
        Path(temp, "runtime/include/ps2/wide_game.hpp").write_text("inline constexpr bool adapter = true;\n", encoding="utf-8")
        check(("choice", "wide") in [r[:2] for r in kit.rows(temp, known)], "and with one it is there")
    good = '[[setting]]\nline = "a"\nlabel = "A"\nfound = ["f", "t"]\ndefault = "x"\nchoices = [["x", "X"], ["y", "Y"]]\n'
    for what, bad in (("twice", good + good), ("default", good.replace('"x"\n', '"z"\n')), ("neither", good.replace('default = "x"\n', "")), ("tab", good.replace('"X"', '"X\\tY"')), ("unknown", good + 'colour = "red"\n')):
        try:
            kit.settings(bad)
            check(False, f"a wrong list is refused: {what}")
        except kit.ListError:
            pass
    check(len(kit.settings(good)) == 1, "a right one is not")
else:
    program = os.path.abspath(sys.argv[1])

    def start(line):
        with tempfile.TemporaryDirectory(prefix="start ", ignore_cleanup_errors=True) as folder:
            keys = Path(folder, "keys.ini")
            keys.write_bytes(f"{MARK}\n{line}\n".encode())
            env = {k: v for k, v in os.environ.items() if not k.startswith(("PS2_", "SDL_"))}
            env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", PS2_KEYS=str(keys), PS2_PAD_NO_HARDWARE="1")
            done = subprocess.run([program, "window", "wait:50"], env=env, cwd=folder, stdin=subprocess.DEVNULL, capture_output=True, timeout=120)
            return line, done.returncode, done.stderr.decode("utf-8", "replace"), keys.read_text(encoding="utf-8")

    lines = [f"{name} = {value}" for name, values in settings.items() for value in values]
    with ThreadPoolExecutor(4) as pool:
        for line, code, log, text in pool.map(start, [*lines, "scale = 2\nvsync = off", "scale = many"]):
            complaints = re.findall(r"read, (\d+) problem", log)
            wrong = line == "scale = many"
            check(code == 0 and complaints[:1] == ["1" if wrong else "0"], f"{line!r}: {'refused' if wrong else 'understood'}", f"exit code {code}: {log[-600:]}")
            own = [row for row in text.splitlines() if row and not row.startswith("#")]
            check(all(row in own for row in line.split("\n")), "  kept", "\n".join(own)[-400:])
            check(MARK not in text and "# Full screen: on or off" in text or "fullscreen" not in settings, "  and the file has got the rest", text[:200])
print(f"start settings: {failed} failed")
sys.exit(1 if failed else 0)
