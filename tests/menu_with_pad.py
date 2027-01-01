"""Everything in the F1 menu that the keyboard can do, a controller can do as well.

    python tests/menu_with_pad.py <ps2audiomenutest>

The same walk three times, with the keys, with the controller's cross and with its left stick: into every row of the main page, through the page
behind it and back. The log and the keys.ini it leaves have to be the same. Then the page "Show keys" alone: it was a message box of the system
before, and a player with nothing but a controller could not close it. Last the picture format. No game, no screen."""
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


def run(commands, before="", extra={}):
    """The exit code, the log, and the keys.ini it left. before: the keys.ini it finds; extra: for its environment"""
    with tempfile.TemporaryDirectory(prefix="menu ", ignore_cleanup_errors=True) as folder:
        keys = Path(folder, "keys.ini")
        env = {k: v for k, v in os.environ.items() if not k.startswith(("PS2_", "SDL_"))}
        env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", PS2_KEYS=str(keys), PS2_PAD_NO_HARDWARE="1", PS2_AUDIO_WAIT_VIDEO="0", **extra)
        if before:
            keys.write_text(before, encoding="utf-8")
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
for part in ("closes (Resume)", "closes (Quick save)", "closes (Quick load)", "closes (back)", "picture format 16:9", "the keys are shown", "input mode: Controller", "mute on"):
    check(part in said, f"the walk comes past: {part}", said[-1500:])
for part in ("mute = ", "sound_when_slow = ", "picture_format = ", "show_speed = ", "less_lag = ", "input_mode = "):  # (not the volume: at 100 % it cannot go up)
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
# The picture format: what was chosen outside the menu, the older line in keys.ini, and what the menu writes. Right is pressed once in every row.
def formats(before="", **extra):
    code, log, keys = run(" ".join(KEYS[step] for step in ["menu"] + ["right", "down"] * ROWS + ["back"]), before, extra)
    said = re.findall(r"^\[(?:menu|video)\] picture format[: ]*(.*)$", log, re.M)
    return said if code == 0 else [f"exit code {code}: {log[-400:]}"], dict(re.findall(r"^(picture_format|widescreen) = (\S+)", keys, re.M)), log


with ThreadPoolExecutor(5) as pool:
    plain, locked, kept, older, wide = [job.result() for job in (pool.submit(formats), pool.submit(formats, PS2_PICTURE_FORMAT="16:9"), pool.submit(formats, PS2_PICTURE_FORMAT="16:9", PS2_PICTURE_FORMAT_KEEP="1"),
                                                                 pool.submit(formats, "widescreen = on\n"), pool.submit(formats, "picture_format = wide\n"))]
camera = not any("no wide camera" in line for line in wide[0])  # this game's camera can be made wider
after = "wide" if camera else "4:3"  # what comes after 16:9
check(plain[0] == ["16:9"] and plain[1] == {"picture_format": "16:9"}, "the menu goes from 4:3 to 16:9 and writes it", str(plain[:2]))
check(locked[0] == ["16:9", "set at the start, not switched"] and not locked[1], "a format from outside stays for the run and is not written", str(locked[:2]))
check(kept[0] == ["16:9", "16:9", after] and kept[1] == {"picture_format": after}, "one from a start window is written, and the menu can change it", str(kept[:2]))
check(older[0] == ["16:9", after] and older[1] == {"picture_format": after, "widescreen": "off"}, "the older line counts, and both lines follow the menu", str(older[:2]))
check(wide[0][1:] == (["4:3"] if camera else ["16:9"]), "the wide camera from keys.ini", str(wide[:2]))
# Full screen is kept as well: the key F11 and the row in F1 write it, and the next start reads it. A start as full screen does not write it.
code, log, keys = run("key:F11")
check(code == 0 and re.search("^fullscreen = on", keys, re.M), "full screen is written", keys[-300:])
code, log, after_f11 = run("key:F11", "fullscreen = on\n")
check(code == 0 and re.search(r"\[video\] requested .*desktop fullscreen", log) and after_f11.strip() == "fullscreen = off", "and read by the next start, which can go back", log[-600:] + after_f11)
for name, got, size in (("4:3", plain, "960x720"), ("16:9", locked, "1280x720"), ("the older line", older, "1280x720"), ("wide", wide, "1280x720" if camera else "960x720")):
    check(f"[video] requested {size}" in got[2], f"the window opens in the shape of the picture: {name}", "\n".join(line for line in got[2].splitlines() if "[video]" in line))

print(f"menu with a controller: {failed} failed")
sys.exit(1 if failed else 0)
