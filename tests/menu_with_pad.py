"""Everything in the F1 menu that the keyboard can do, a controller can do as well.

    python tests/menu_with_pad.py <ps2audiomenutest>

The same walk three times, with the keys, with the controller's cross and with its left stick: into every row of the main page, through the page
behind it and back. The log and the keys.ini it leaves have to be the same. Then the page "Show keys" alone: it was a message box of the system
before, and a player with nothing but a controller could not close it. No game, no screen."""
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

program = os.path.abspath(sys.argv[1])
KEYS = dict(menu="key:F1", up="key:Up", down="key:Down", left="key:Left", right="key:Right", yes="key:Return", back="key:Escape")
CROSS = dict(menu="pad:guide", up="pad:dpup", down="pad:dpdown", left="pad:dpleft", right="pad:dpright", yes="pad:a", back="pad:b")
STICK = {**CROSS, "up": "stick:-32000 stick:-31000 stick:0", "down": "stick:32000 stick:31000 stick:0"}  # a held stick is one step
ROWS, failed = 19, 0


def check(ok, what, more=""):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else more, flush=True)


def run(commands):
    """The exit code, the log, and the keys.ini it left"""
    with tempfile.TemporaryDirectory(prefix="menu ", ignore_cleanup_errors=True) as folder:
        keys = Path(folder, "keys.ini")
        env = {k: v for k, v in os.environ.items() if not k.startswith(("PS2_", "SDL_"))}
        env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", PS2_KEYS=str(keys), PS2_PAD_NO_HARDWARE="1", PS2_AUDIO_WAIT_VIDEO="0")
        done = subprocess.run([program, "window", *commands.split()], env=env, cwd=folder, stdin=subprocess.DEVNULL, capture_output=True, timeout=240)
        log = done.stderr.decode("utf-8", "replace").replace("\r\n", "\n")
        return done.returncode, log, keys.read_text(encoding="utf-8") if keys.exists() else ""


def walk():
    steps = []
    for row in range(ROWS):
        steps += ["menu"] + ["down"] * row + ["yes"] + ["right", "down"] * 9 + ["left", "up", "back", "back", "back"]
    return steps


def walked(device):
    """What the menu said on the walk, and the keys.ini it left"""
    code, log, keys = run(" ".join(device[step] for step in walk()))
    if code or "> end" not in log:
        return [f"exit code {code}: {log[-400:]}"], ""
    said = []
    for line in log.splitlines():
        if line.startswith("[menu]"):
            line = re.sub(r" after [\d.]+ s| at frame \d+", "", line)
            line = re.sub(r"\((key F1|the controller's Guide button)\)", "(opened)", line)
            said.append(re.sub(r"\((Esc|Circle)\)", "(back)", line))
    return said, keys


with ThreadPoolExecutor(3) as pool:
    by_keys, by_cross, by_stick = pool.map(walked, (KEYS, CROSS, STICK))
said = "\n".join(by_keys[0])
# the walk reaches what it should; without this an empty log would pass
check(said.count("the quick menu opens") == ROWS, "the menu opens for every row", said[-600:])
for part in ("closes (Resume)", "closes (Quick save)", "closes (Quick load)", "closes (back)", "widescreen", "the keys are shown", "input mode: Controller", "mute on"):
    check(part in said, f"the walk comes past: {part}", said[-1500:])
for part in ("mute = ", "sound_when_slow = ", "show_speed = ", "less_lag = ", "input_mode = "):  # (not the volume: at 100 % it cannot go up)
    check(re.search("^" + part, by_keys[1], re.M), f"and writes: {part}", by_keys[1][-600:])  # (the file has the same words in its comments)
for name, got in (("cross", by_cross), ("left stick", by_stick)):
    first = next((f"line {i + 1}: {a!r} by keyboard, {b!r}" for i, (a, b) in enumerate(zip(by_keys[0], got[0])) if a != b), f"{len(by_keys[0])} lines by keyboard, {len(got[0])}")
    check(got[0] == by_keys[0], f"the same by the controller's {name}", first)
    check(got[1] == by_keys[1], f"the same keys.ini by the {name}", got[1][-600:])

# "Show keys" stands four above Resume. Each press with what the menu says to it. Circle goes back, and so does Cross on any line.
OPENS, SHOWN, CLOSES = "the quick menu opens", "the keys are shown", "the quick menu closes (Circle)"
steps = [("pad:guide", OPENS), *[("pad:dpup", "")] * 4, ("pad:a", SHOWN), *[("pad:dpdown", "")] * 3, ("pad:b", ""),  # the main page again
         ("pad:a", SHOWN), *[("stick:32000", ""), ("stick:0", "")] * 2, ("pad:a", ""),
         ("pad:a", SHOWN), ("pad:dpup", ""), ("pad:a", ""),  # the last line, Back
         ("pad:b", CLOSES)]
code, log, _ = run(" ".join(step for step, _ in steps))
answers = [part.partition("\n")[2] for part in re.split("^> ", log, flags=re.M)[1:]]
check(code == 0 and len(answers) == len(steps) + 1, "the page Show keys is opened and left by controller", f"exit code {code}: {log[-400:]}")
for i, ((step, wanted), answer) in enumerate(zip(steps, answers)):
    menu = [line for line in answer.splitlines() if line.startswith("[menu]")]
    check(menu and wanted in menu[-1] if wanted else not menu, f"step {i + 1}, {step}: {wanted or 'nothing is said'}", str(menu))
print(f"menu with a controller: {failed} failed")
sys.exit(1 if failed else 0)
