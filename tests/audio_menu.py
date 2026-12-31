"""The quick menu's Sound page, without a game, a visible window or a sound.

    python tests/audio_menu.py <ps2audiomenutest> [<folder for pictures>]

Runs the checks of tests/audio_menu_test.cpp, then the window's own code under SDL's dummy screen: with SDL's dummy sound device for the
device switch, and with SDL's disk driver, whose file is what the device was handed, for the volume."""
import array
import math
import os
import re
import pathlib
import subprocess
import sys
import tempfile

exe = os.path.abspath(sys.argv[1])
failed = checks = 0
DEVICE = "System audio output device"  # the one device SDL's dummy driver has
# (the second line keeps a game with driving keys of its own from replacing the file, as it does with one that has only the old keys)
START = "# mine\n# layout: driving keys (this line tells the program that the keys above are not the old ones)\nlook = sharp\n"


def check(ok, what, more=""):
    global failed, checks
    checks += 1
    if not ok:
        failed += 1
        print("  FAIL", what, more)


def window(keys, commands, driver="dummy", **more):
    """open_window() with this keys.ini and these commands: the log and the keys.ini after it"""
    with tempfile.TemporaryDirectory() as folder:
        path = pathlib.Path(folder, "keys.ini")
        path.write_text(keys, encoding="utf-8", newline="\n")
        raw = pathlib.Path(folder, "sound.raw")
        env = {k: v for k, v in os.environ.items() if not k.startswith(("PS2_", "SDL_"))}
        env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER=driver, SDL_DISKAUDIOFILE=str(raw), PS2_KEYS=str(path), PS2_PAD_NO_HARDWARE="1", PS2_AUDIO_WAIT_VIDEO="0", **more)  # (the device starts without the pictures of a game)
        run = subprocess.run([exe, "window", *commands.split()], env=env, cwd=folder, capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=120)
        check(run.returncode == 0 and "> end" in run.stderr, "the window part ends", f"exit code {run.returncode}: {run.stderr[-300:]}")
        check("SLOW" not in run.stderr, "nothing holds the window for half a second")
        samples = array.array("h")
        global wheel_ini
        wheel_ini = pathlib.Path(folder, "wheel.ini").read_text() if pathlib.Path(folder, "wheel.ini").exists() else ""
        if raw.exists():
            samples.frombytes(raw.read_bytes()[: raw.stat().st_size // 4 * 4])
        return run.stderr, path.read_text(encoding="utf-8"), samples


def tones(samples):
    """the tones in the sound: (loudest sample, length in ms) of every stretch between 20 ms of silence"""
    found, peak, start, quiet = [], 0, None, 0
    for i in range(0, len(samples), 2):
        v = max(abs(samples[i]), abs(samples[i + 1]))
        if v:
            start = i if start is None else start
            peak, quiet = max(peak, v), 0
        elif start is not None:
            quiet += 1
            if quiet > 960:
                found.append((peak, (i - start) / 96.0 - 20))
                peak, start, quiet = 0, None, 0
    return found


plain = subprocess.run([exe], capture_output=True, text=True, env={**os.environ, "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"})
print(plain.stdout.strip())
check(plain.returncode == 0, "the checks without a window")
rows = int(re.search(r"rows: (\d+)", plain.stdout)[1])  # then Back; 6 with the mix headroom, 5 in a game that has it elsewhere

to_sound = "key:F1 key:Up key:Up key:Up key:Up key:Up key:Return "  # from Resume: Quit, Change keys, Sticks and triggers, Show keys, Sound

# a game may complete a short keys.ini with lines of its own at the first start; the checks below begin with that file
_, START, _ = window(START, "wait:20")
_, again, _ = window(START, "wait:20")
check(again == START and "look = sharp" in START, "a start leaves a complete keys.ini alone", again)

# nothing set: nothing written, nothing said
log, keys, _ = window(START, "wait:50 key:F1 key:F1")
check(keys == START, "opening and closing the menu writes nothing")
check("volume" not in log and "system's default" not in log, "no word about the sound with the default settings")

# keyboard
log, keys, _ = window(START, to_sound + "key:Left held:Left held:Left key:Right key:Down key:Return key:Down key:Right key:Down key:Down key:Left key:Escape key:Escape")
check(keys == START + "volume = 90\nmute = on\nmute_in_background = on\nsound_when_slow = as_it_comes\n", "every row by keyboard", keys)
check("the quick menu closes (Esc)" in log, "Esc twice: back, then out")
# the same file again, as at the next start
log, after, _ = window(keys, to_sound + "key:Right key:Down key:Left key:Down key:Left key:Down key:Down key:Return")
check("volume 90%, muted, muted in the background" in log and "as it comes" in log.split("> ")[0], "a restart takes them", log[:600])
check(after == START + "volume = 95\nmute = off\nmute_in_background = off\nsound_when_slow = stretched\n", "and they go back", after)
# controller
log, keys, _ = window(START, "pad:guide " + "pad:dpup " * 5 + "pad:a pad:dpleft pad:dpleft pad:dpdown pad:a pad:b pad:b")
check(keys == START + "volume = 90\nmute = on\n", "by controller", keys)
check("the quick menu closes (Circle)" in log, "Circle twice: back, then out")
# mouse
log, keys, _ = window(START, to_sound + "bar:40 up drag:90 bar:30 drag:65 up drag:5 row:1 row:2 " + f"row:{rows}")
check(keys == START + "volume = 65\nmute = on\nmute_in_background = on\n", "by mouse: the bar pressed, dragged, let go; rows clicked", keys)

# the device
gone = START + "sound_device = Gone Headset\n"
log, keys, _ = window(gone, "wait:50 " + to_sound + "key:Escape")
check("(Gone Headset) is not there: the system's default plays" in log and keys == gone, "a saved device that is missing: the default plays, the name stays", log[:500])
log, keys, _ = window(START, to_sound + "key:Down key:Down key:Down key:Right held:Right wait:50 key:Right key:Left")
check(keys == START + f"sound_device = {DEVICE}\n", "chosen in the menu", keys)
check(log.count("[audio] the sound now plays on") == 3, "a switch for each press, none for a held key", log)
chosen = START + f"sound_device = {DEVICE}\n"
keeper = "device keeper: 1" in plain.stdout  # a game whose helper thread opens a lost device again (host/sound_device.hpp): it needs a moment, and SDL must not end before it
for menu in ("", to_sound) if keeper else ():
    log, keys, _ = window(chosen, f"wait:50 {menu} removed wait:700 added wait:700 removed wait:700 added wait:700")
    lines = [line for line in log.splitlines() if "is gone" in line or "is back" in line or "now plays on" in line]
    check([("gone" if "is gone" in line else "back" if "is back" in line else "chosen" if DEVICE in line else "default") for line in lines] == ["gone", "back", "chosen"] * 2,
          "unplugged twice: the sound comes back, on the chosen device" + (" (menu open)" if menu else ""), str(lines))
    check(keys == chosen, "the choice stays in keys.ini")
for menu in ("", to_sound) if not keeper else ():
    log, keys, _ = window(chosen, f"wait:50 {menu} removed wait:100 added wait:100 added removed removed wait:50")
    lines = [line for line in log.splitlines() if "now plays on" in line or "is gone" in line]
    check(f"sound device {DEVICE} (dummy)" in log, "the saved device plays from the start")
    check([("gone" if "is gone" in line else "default" if "default" in line else "chosen") for line in lines] == ["gone", "default", "chosen", "gone", "default", "gone", "default"],
          "unplugged: the default; plugged in again: the chosen one" + (" (menu open)" if menu else ""), str(lines))
    check(keys == chosen, "the choice stays in keys.ini")

# the headroom: 0, 3, ... 12 and round, kept for the next start
if rows == 6:
    to_headroom = to_sound + "key:Down " * 5
    log, keys, _ = window(START, to_headroom + "key:Right key:Right")
    check(keys == START + "mix_headroom_db = 6\n" and "[menu] mix headroom 6 dB" in log, "headroom in the menu", keys)
    log, keys, _ = window(keys, to_headroom + "key:Left key:Left key:Left")
    check(keys == START + "mix_headroom_db = 12\n", "a restart takes it, and left of 0 is 12", keys)

# the page "Steering wheel", with a virtual wheel: F6, asking for all lines, what wheel.ini gets
turns = "".join(f"axis:{n}:{v} wait:1100 axis:{n}:0 wait:400 " for n, v in ((0, -32768), (0, 32767), (1, 32767), (2, 32767)))
actions = {"PS2_PAD_PROFILE": "wheel", "PS2_WHEEL_ACTIONS": "up|Gear up|12;down|Gear down|11;look|Look back|10"}
log, keys, _ = window(START, "wheel wait:50 key:F6 wait:50 key:Return wait:1300 " + turns + "button:3:1 wait:50 button:3:0 wait:400 key:Space wait:50 button:1:1 wait:50 button:1:0 wait:400 key:Escape key:Escape", **actions)
old, _, own = wheel_ini.partition("wheel-v2")  # first what a released version reads
lines = [line.split() for line in ("wheel-v2" + own).splitlines()]
check(old.startswith("wheel-v1 3 100\n") and len(old.splitlines()) == 10, "the part for released versions comes first", wheel_ini)
check([(l[0], *l[2:]) for l in lines[1:]] == [("left", "a", "0", "0", "-32768"), ("right", "a", "0", "0", "32767"), ("gas", "a", "1", "0", "32767"), ("brake", "a", "2", "0", "32767"),
                                             ("up", "b", "3", "0", "0"), ("look", "b", "1", "0", "0")], "all lines asked for, one left out", wheel_ini)
check("the quick menu opens (key F6)" in log and "the quick menu closes (Esc)" in log and keys == START, "F6 opens the page, Esc twice ends it", log[-600:])
log, _, _ = window(START, "wheel key:F6 wait:50 key:Return wait:100 key:F6 wait:50", **actions)
check("the quick menu closes (its key)" in log and not wheel_ini, "F6 ends it while it asks, nothing is saved", log[-600:])
log, _, _ = window(START, "wheel key:F6 wait:50")
check("the quick menu opens" not in log, "F6 is no key of the program without the wheel layout")

# switches of the environment win
log, keys, _ = window(START, to_sound + "key:Down key:Down key:Down key:Right key:Down key:Return", PS2_AUDIO_STRETCH="0", SDL_AUDIO_DEVICE_NAME=DEVICE)
check(keys == START, "PS2_AUDIO_STRETCH and SDL_AUDIO_DEVICE_NAME: the rows change nothing", keys)
check("stretching is off" in log, "PS2_AUDIO_STRETCH=0 counts")
log, _, _ = window(START + "sound_when_slow = as_it_comes\n", "wait:20", PS2_AUDIO_STRETCH="1")
check("stretching is off" not in log, "PS2_AUDIO_STRETCH=1 wins over keys.ini")

# what the device is handed (a tone for every change; the game's sound is not there): 100 %, 40 %, muted, 40 % again; then with "mute in the
# background" in front (40 %), behind another window (nothing), in front again (40 %)
log, _, sound = window(START, "wait:200 " + to_sound + "key:Right wait:400 bar:40 up wait:400 row:1 bar:40 up wait:400 row:1 wait:400 row:2 bar:40 up wait:400 away bar:40 up wait:400 front wait:50 bar:40 wait:400", driver="disk")
heard = tones(sound)
soft = 3500 * 0.4 ** (5 / 3)
print("tones:", [(p, round(ms)) for p, ms in heard])
check(len(heard) == 5 and abs(heard[0][0] - 3500) < 5 and all(abs(p - soft) < 5 for p, _ in heard[1:]), f"3500 at 100 %, {soft:.0f} at 40 %, nothing when muted")
# a held key and a drag: one tone that goes on, no step in it larger than its own wave and the ramp make
log, _, sound = window(START, "wait:200 " + to_sound + "held:Left wait:30 " * 1 + "held:Left wait:35 " * 12 + "bar:80 drag:85 wait:20 drag:90 wait:20 drag:95 wait:300 bar:60 wait:60 row:1 wait:200", driver="disk")
steps = max(abs(sound[i + 2] - sound[i]) for i in range(0, len(sound) - 2, 2)) if sound else 0
limit = 3500 * 2 * math.pi * 660 / 48000 + 2 * 3500 / 240 + 3500 / 480 + 2
print("held key and drag:", [(p, round(ms)) for p, ms in tones(sound)], f"largest step {steps}, allowed {limit:.0f}")
check(0 < steps <= limit, "no click")

if len(sys.argv) > 2:
    from PIL import Image

    out = pathlib.Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    subprocess.run([exe, "pictures", str(out)], check=True)
    for ppm in out.glob("*.ppm"):
        Image.open(ppm).save(ppm.with_suffix(".png"))
        ppm.unlink()

print(f"audio menu: {checks} checks, {failed} failed")
sys.exit(1 if failed else 0)
