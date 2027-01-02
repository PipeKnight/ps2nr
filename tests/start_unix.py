"""The start program on Linux and macOS (scripts/start_unix.py), from the package that scripts/start_program.py makes. The disc, the game's setup and the
player's answers are made up.

    python tests/start_unix.py

The first half asks its questions to a stand-in and runs on every system. The second half starts the package as a desktop does, with programs in the place
of zenity, kdialog and osascript that write down what they were asked. Whether the real dialogs look right is not tested here."""
import contextlib
import io
import json
import os
from pathlib import Path
import shutil
import signal
import stat
import subprocess
import sys
import tarfile
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
sys.dont_write_bytecode = True
PYTHON = "/usr/bin/python3" if sys.platform == "darwin" else sys.executable  # Apple's own is the oldest one that players have
PROFILE = """schema = 1
game = "made-up"
title = "Made-up Game"
[[disc]]
serial = "SLES-00000"
[[disc]]
serial = "SLUS-00000"
[start]
space = [1, 1]
note = "More is under F1."
[[start.setting]]
name = "controls"
label = "Controls"
choices = [["Controller"], ["Wheel", "--controls wheel"]]
"""
SETUP = '''import json, os, sys, time
from pathlib import Path
data = Path(os.environ["MADE_UP_DATA"])
(data / "logs").mkdir(parents=True, exist_ok=True)
(data / "called.json").write_text(json.dumps({"args": sys.argv[1:], "input": sys.stdin.read()}))
say = json.loads((data / "say.json").read_text()) if (data / "say.json").exists() else {}
for line in say.get("lines", []):
    print(line, flush=True)
    time.sleep(say.get("pause", 0))
if "log" in say:
    (data / "logs/setup-20270102-000000.log").write_text(say["log"])
if "asleep" in say:
    (data / "asleep").write_text(str(os.getpid()))
    time.sleep(60)
sys.exit(say.get("code", 0))
'''
STAND_IN = '''#!%s
import json, os, sys
from pathlib import Path
folder = Path(os.environ["STAND_IN"])
me = Path(sys.argv[0]).name
with (folder / "asked.txt").open("a", encoding="utf-8") as file:
    file.write(json.dumps([me, *sys.argv[1:]]) + "\\n")
if "--progress" in sys.argv:
    for line in iter(sys.stdin.readline, ""):  # it is ended by force when the bar is no longer needed
        with (folder / "bar.txt").open("a", encoding="utf-8") as file:
            file.write(line)
    sys.exit(0)
if me.startswith("qdbus") or me == "open":
    print("false")
    sys.exit(0)
if "--progressbar" in sys.argv:
    print("org.kde.kdialog-1 /ProgressDialog")
    sys.exit(0)
if {"--info", "--msgbox", "--error"} & set(sys.argv) or any("display dialog" in a for a in sys.argv):
    sys.exit(0)
answers = (folder / "answers.txt").read_text(encoding="utf-8").split("\\n")
(folder / "answers.txt").write_text("\\n".join(answers[1:]), encoding="utf-8")
if not answers[0]:
    sys.exit("execution error: User canceled. (-128)" if me == "osascript" else 1)
if answers[0] == "broken":
    print("cannot open display", file=sys.stderr)
    sys.exit(1)
print(answers[0])
'''
failed = 0


def check(ok, what, more=""):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else f"\n{more}", flush=True)


def image(path, program):
    """The smallest picture of a disc: its description, one folder, SYSTEM.CNF and a program"""
    data = bytearray(22 * 2048)

    def put(at, what):
        data[at:at + len(what)] = what

    def entry(name, sector, size):
        return bytes([33 + len(name) + (len(name) + 1) % 2, 0]) + sector.to_bytes(4, "little") + sector.to_bytes(4, "big") + size.to_bytes(4, "little") + size.to_bytes(4, "big") + bytes(
            7) + b"\0\0\0\1\0\0\1" + bytes([len(name)]) + name + bytes((len(name) + 1) % 2)
    config = f"BOOT2 = cdrom0:\\{program};1\r\nVER = 1.00\r\n".encode()
    put(16 * 2048, b"\1CD001\1")
    put(16 * 2048 + 80, (22).to_bytes(4, "little") + (22).to_bytes(4, "big"))
    put(16 * 2048 + 156, entry(b"\0", 18, 2048))
    put(17 * 2048, b"\xffCD001\1")
    put(18 * 2048, entry(b"\0", 18, 2048) + entry(b"\1", 18, 2048) + entry(f"{program};1".encode(), 20, 64) + entry(b"SYSTEM.CNF;1", 19, len(config)))
    put(19 * 2048, config)
    put(20 * 2048, b"\x7fELF")
    path.write_bytes(data)
    return path


class Player:
    """Answers the questions. A pick is answered with a word that only one row has in it"""

    def __init__(self, *answers):
        self.answers, self.asked, self.told, self.bars = list(answers), [], [], []

    def next(self, kind, text, rows=()):
        self.asked.append((kind, text, list(rows)))
        return self.answers.pop(0)

    def pick(self, text, rows, at=0):
        said = self.next("pick", text, rows)
        found = [i for i, row in enumerate(rows) if said is not None and said in row]
        assert said is None or len(found) == 1, (said, rows)
        self.at = at
        return found[0] if found else None

    def file(self, text, kinds):
        return self.next("file", text, kinds)

    def folder(self, text, at):
        return self.next("folder", text)

    def tell(self, text):
        self.told.append(text)

    def held(self):
        return False

    def progress(self):
        bar = Bar()
        self.bars.append(bar)
        return bar


class Bar:
    def __init__(self):
        self.said, self.ended, self.cancel = [], False, False

    def show(self, part, text):
        self.said.append((part, text))

    def closed(self):
        return self.cancel

    def close(self):
        self.ended = True


def made(temp):
    """The package, unpacked"""
    (temp / "own/tools").mkdir(parents=True)
    (temp / "own/tools/desktop.py").write_text(SETUP)
    (temp / "made-up.toml").write_text(PROFILE, encoding="utf-8")
    done = []
    for out in ("out", "again"):
        done.append(subprocess.run([sys.executable, "-B", ROOT / "scripts/start_program.py", "--system", "linux", "--profile", temp / "made-up.toml", "--version", "1.2.3-dev", "--support", temp / "own", "--out",
                                    temp / out], capture_output=True, text=True, errors="replace"))
    check(done[0].returncode == 0, "the package for Linux is made, on every system", done[0].stdout + done[0].stderr)
    packed = temp / "out/MadeupGameRecomp-Linux-x64.tar.gz"
    check(packed.read_bytes() == (temp / "again" / packed.name).read_bytes(), "twice the same")
    with tarfile.open(packed) as archive:
        names = {m.name.split("/", 1)[1]: m.mode for m in archive.getmembers()}
        archive.extractall(temp / "unpacked", **({"filter": "data"} if hasattr(tarfile, "data_filter") else {}))
    check(names["AppRun"] & 0o111 and not names["support/tools/desktop.py"] & 0o111 and "support/start/start_unix.py" in names and not any("portable.ps1" in n for n in names), "with everything it needs", str(names))
    return temp / "unpacked/MadeupGameRecomp-Linux-x64"


def first_half(temp, package, right, wrong):
    sys.path.insert(0, str(package / "support/start"))
    import game_folder
    import setup_kit as kit
    import start_choices
    import start_unix
    check(Path(start_unix.__file__).parent == package / "support/start", "the program of the package is tested, not the one of the source")
    about = json.loads((package / "support/start.json").read_text(encoding="utf-8"))
    home = temp / "player ü"
    home.mkdir()
    for name in [n for n in os.environ if n in ("XDG_DATA_HOME", "MADE_UP_DATA", "APPIMAGE", "APPDIR")]:
        del os.environ[name]

    def start(*answers, args=()):
        player = Player(*answers)
        program = start_unix.StartProgram(about, player, home)
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = program.run(list(args))
        assert not player.answers, player.answers
        return code, out.getvalue(), err.getvalue(), player, program

    def called(data):
        said = json.loads((data / "called.json").read_text())
        (data / "called.json").unlink()
        return said

    # questions that change nothing
    code, out, *_ = start(args=["--version"])
    check((code, out) == (0, "Made-up Game Recomp 1.2.3-dev\n"), "the version", out)
    code, out, *_ = start(args=["--help"])
    check(code == 0 and all(w in out for w in ("--inspect-disc", "--prepare", "--direct", "SLES-00000, or USA, SLUS-00000", "(.iso)")), "the help", out)
    code, out, _, _, program = start(args=["--where"])
    check(code == 0 and "Nothing is there yet" in out and str(program.folder.usual / "MadeupGame.ps2") in out, "where the files would be", out)
    code, out, *_ = start(args=["--inspect-disc", "--disc", str(right)])
    check((code, out) == (0, "SLES-00000\n"), "looks at a disc", out)
    code, out, err, player, _ = start(args=["--inspect-disc", "--disc", str(wrong)])
    check(code == 1 and "SLES_111.11" in err and "wrong-input" not in out and not player.told, "another game is refused", out + err)
    code, out, err, *_ = start(args=["--prepare", "--disc", str(wrong)])
    check(code == 1 and out.startswith("wrong-input game This is not a disc that Made-up Game can use"), "a launcher is told to ask for another image", out + err)
    code, _, err, *_ = start(args=["--prepare"])
    check(code == 1 and "add --disc IMAGE" in err, "no image, nobody to ask", err)
    code, _, err, player, _ = start(args=["--move"])
    check(code == 1 and player.told == ["There are no files of the game to move yet"], "nothing to move", err)
    code, *_ = start(None)
    check(code == 0 and not any(home.iterdir()), "the window is closed: nothing happens", str(list(home.iterdir())))

    # the first start
    code, _, _, player, program = start("Start the game", "Disc image: not chosen", str(wrong), "Disc image: ", str(right), "Resolution: ", "2x", "Controls: Controller", "Wheel", "Start the game",
                                        "Use this folder")
    data = program.folder.usual
    check(code == 0 and "Please choose your disc image first" in player.asked[1][1] and "SLES_111.11" in player.asked[3][1], "only the right disc lets the game start", str(player.asked))
    check("SLES-00000" in player.asked[0][1] and "More is under F1." in player.asked[0][1], "the window says which disc it wants")
    check(called(data) == {"args": ["--disc", str(right), "--controls", "wheel"], "input": ""}, "image and settings go to the setup, its input is empty")
    check((data / "keys.ini").read_text() == start_choices.MARK + "\nscale = 2\n" and "controls = --controls wheel" in (data / "start.txt").read_text() and (data / "About this folder.txt").is_file(), "and are kept",
          (data / "keys.ini").read_text())
    check(program.folder.find() == data and not program.folder.note.exists(), "the usual folder needs no note")

    # the next starts
    code, _, _, player, _ = start("every start: yes", "Start the game")
    check(code == 0 and "Resolution: 2x" in player.asked[0][2] and "Controls: Wheel" in player.asked[0][2] and len(player.asked) == 2, "the window again, with what was chosen; the folder no more", str(player.asked))
    called(data)
    code, _, _, player, _ = start()
    check(code == 0 and not player.asked and called(data)["args"][2:] == ["--controls", "wheel"], "switched off, it stays away, and the settings still count")
    code, _, _, player, _ = start(None, args=["--settings"])
    check(code == 0 and len(player.asked) == 1 and not (data / "called.json").exists(), "--settings brings it back")
    (data / "disc.txt").write_text(f"{wrong}\n", encoding="utf-8")
    code, _, _, player, _ = start("Disc image: ", str(right), "Start the game")
    check(code == 0 and "SLES_111.11" in player.asked[0][1], "an image that is the wrong one now is asked for again", str(player.asked))
    called(data)

    # what the setup says
    def setup(**says):
        (data / "say.json").write_text(json.dumps(says))

    setup(lines=["progress 0.10 Translating", "a line", "progress 0.50 Compiling, 5 of 10", "progress 1.00 Ready", "the game runs"])
    code, out, _, player, _ = start()
    check(code == 0 and player.bars[0].said == [(0.1, "Translating"), (0.5, "Compiling, 5 of 10")] and player.bars[0].ended and len(player.bars) == 1 and "a line\n" in out, "a bar for the setup, gone when the game begins",
          str(player.bars and player.bars[0].said) + out)
    setup(lines=["Using the finished game"])
    code, _, _, player, _ = start()
    check(code == 0 and not player.bars, "a finished game shows none")
    setup(code=1, log="many lines\nThe setup stopped: Too little space: 2 GB needed\n")
    code, _, _, player, _ = start()
    check(code == 1 and len(player.told) == 1 and player.told[0].startswith("The setup stopped: Too little space") and "to another drive" in player.told[0], "the last words of the log are shown, and what helps", str(player.told))
    old = time.time() - 1000
    os.utime(data / "logs/setup-20270102-000000.log", (old, old))
    setup(code=7)
    code, _, _, player, _ = start()
    check(code == 7 and "stopped with an error" in player.told[0] and "Too little" not in player.told[0], "an older log is not taken for the reason", str(player.told))
    setup(code=3)
    code, _, _, player, _ = start()
    check(code == 3 and player.told == [str(kit.Running())], "the setup says that the game runs", str(player.told))
    (data / "say.json").unlink()
    with kit.holding(data / "cache/setup"):
        code, _, _, player, _ = start(args=["--settings"])
        check(code == 3 and not player.asked and player.told == [str(kit.Running())], "a second start is refused before the window", str(player.told))

    # moving
    (data / "MadeupGame.ps2").write_text("the memory card")
    (data / "cache/setup/big").write_text("compiled")
    inside = image(data / "my disc.iso", "SLES_000.00")
    (data / "disc.txt").write_text(f"{inside}\n", encoding="utf-8")
    if os.name != "nt":  # there the folder of an open file cannot be renamed, and another program has this task
        full = temp / "full folder"
        full.mkdir()
        (full / "loose file").write_text("not of the game")
        code, _, _, player, _ = start("Move the game's files", str(full), None, args=["--settings"])
        new = full / "MadeupGameRecomp"
        check(code == 0 and not data.exists() and (new / "MadeupGame.ps2").read_text() == "the memory card" and str(new) in player.told[0], "moved from the window, never among other files", str(player.told))
        check((new / "disc.txt").read_text(encoding="utf-8") == f"{new / 'my disc.iso'}\n", "an image in the folder moves along")
        code, _, _, player, program = start()
        check(code == 0 and program.folder.find() == new and called(new)["args"][1] == str(new / "my disc.iso"), "and the game starts from there", str(player.asked))
        with kit.holding(new / "cache/setup"):
            code, out, err, *_ = start(args=["--move", str(temp / "elsewhere")])
            check(code == 3 and new.exists() and not (temp / "elsewhere").exists(), "nothing moves while the game runs", out + err)
        code, out, err, *_ = start(args=["--move", str(new / "inside")])
        check(code == 1 and "inside the other" in err and not (new / "inside").exists(), "nor into itself", out + err)
        code, out, err, *_ = start(args=["--move", str(data)])
        check(code == 0 and (data / "MadeupGame.ps2").exists() and not program.folder.note.exists(), "back to the usual folder", out + err)
    other = temp / "other drive"
    program.folder.copy(data, other, lambda words: None)
    check(not data.exists() and (other / "MadeupGame.ps2").read_text() == "the memory card" and (other / "cache/setup/big").exists() and not (other / game_folder.UNFINISHED).exists() and program.folder.find() == other,
          "to another drive: copied, compared, then deleted")
    real, kit.digest = kit.digest, lambda path: str(path)  # no two files are the same now
    try:
        program.folder.copy(other, temp / "third", lambda words: None)
        check(False, "a copy that differs is noticed")
    except OSError as error:
        check("differs from the original" in str(error) and not (temp / "third").exists() and program.folder.find() == other and (other / "MadeupGame.ps2").exists(), "a copy that differs: nothing was moved", str(error))
    kit.digest = real
    theirs, bare, cards = temp / "Other Game", temp / "Not Played", temp / "memcards"
    for folder in theirs, bare / "cache", cards:
        folder.mkdir(parents=True)
    for file in theirs / "Other.ps2", theirs / "keys.ini", cards / "Mcd001.ps2":
        file.write_text("")
    (bare / game_folder.ABOUT).write_text("Other Game Recomp\n\nEverything")
    for folder, what in ((theirs, "another game's folder"), (theirs / "states/deep", "a folder inside it"), (bare, "one that was only set up and has no memory card yet")):
        try:
            said = str(program.folder.choose(folder))
        except game_folder.Unfit as error:
            said = str(error)
        check("another game" in said and not program.folder.ours(folder), f"refused: {what}", said)
        try:
            said = str(program.folder.move(other, folder))
        except game_folder.Unfit as error:
            said = str(error)
        check("another game" in said and (other / "MadeupGame.ps2").exists(), f"nothing is moved there: {what}", said)
    check(program.folder.choose(cards) == cards / "MadeupGameRecomp", "beside the memory cards of an emulator it gets a folder of its own")
    (bare / game_folder.ABOUT).write_text(program.notes(), encoding="utf-8")
    check(program.folder.choose(bare) == bare, "and a folder that names this game is its own")
    for bad, words in (("one a:b", "one of these"), ("one a;b", "one of these")):
        check(words in (program.folder.problem(temp / bad, 0) or ""), f"refused: a folder named {bad}")
    check("Too little space" in program.folder.problem(temp, 1 << 60), "refused: a drive without room")

    # a player renamed the memory card: the text with this game's title says whose folder it is
    renamed = temp / "Renamed Card"
    renamed.mkdir()
    (renamed / "old card.ps2").write_bytes(b"saves")
    (renamed / "keys.ini").write_text("")
    for title, own in ("", False), ("Made-up Game Recomp\n\nmore", True), ("Other Recomp\n\nmore", False):
        (renamed / "About this folder.txt").write_text(title)
        check(program.folder.ours(renamed) == own and (program.folder.foreign(renamed) is None) == own, f"a folder with a renamed memory card and the title {title[:18].strip()!r}: {'its own' if own else 'not its own'}")
    older = temp / "older" / program.folder.name  # a version that wrote no text yet: then the folder's usual name does
    older.parent.mkdir()
    renamed.rename(older)
    (older / "About this folder.txt").unlink()
    check(program.folder.ours(older) and program.folder.foreign(older) is None, "a folder without the text is known by its name")
    (older / "About this folder.txt").write_text("Other Recomp\n\nmore")
    check(not program.folder.ours(older) and program.folder.foreign(older) is not None, "but the title counts before the name")
    shutil.rmtree(older.parent)

    # the lines of keys.ini, in the cases where the older line and the newer one disagree
    listed = "setting\tpicture_format\tPicture\ndefault\t4:3\nolder\twidescreen\ton\t16:9\nchoice\t4:3\tPlain\nchoice\t16:9\tWide\n"
    for text, shown, chosen, written in (("", "Plain", 1, "picture_format = 16:9\n"), ("widescreen = on\n", "Wide", 0, "widescreen = off\npicture_format = 4:3\n"),
                                         ("Picture-Format=16:9 # mine\r\nx = 1\r\n", "Wide", 0, "picture_format = 4:3\r\nx = 1\r\n"), ("picture_format = 21:9\n", "As set in the game: 21:9", 0, "picture_format = 21:9\n"),
                                         ("widescreen = on\npicture_format = 4:3\n", "Wide", 1, "widescreen = on\npicture_format = 4:3\n")):
        setting = start_choices.Choices("x", listed, []).kept[0]
        setting.read(text)
        was = setting.texts[setting.chosen]
        setting.chosen = chosen
        check(was == shown and setting.write(text) == written, f"keys.ini: {text!r}", f"{was!r} {setting.write(text)!r}")


def second_half(temp, package, right, wrong):
    tools, home = temp / "stand-ins", temp / "second home"
    tools.mkdir()
    home.mkdir()
    for name in ("python3",) if sys.platform != "darwin" else ():
        (tools / name).symlink_to(PYTHON)
    mac = sys.platform == "darwin"

    def stand_in(*names):
        for name in names:
            (tools / name).write_text(STAND_IN % PYTHON)
            (tools / name).chmod(0o755)

    data = home / ("Library/Application Support" if mac else ".local/share") / "MadeupGameRecomp"
    env = {"HOME": str(home), "PATH": f"{tools}:/usr/bin:/bin:/usr/sbin:/sbin", "LANG": "C.UTF-8", "STAND_IN": str(temp), "DISPLAY": ":99"}
    runner = package / "AppRun"
    if mac:  # the app has its files elsewhere
        runner = package / "support/AppRun"
        runner.write_bytes((package / "AppRun").read_bytes())
        runner.chmod(0o755)

    def start(*args, answers=(), **more):
        (temp / "answers.txt").write_text("\n".join(answers), encoding="utf-8")
        for name in ("asked.txt", "bar.txt"):
            (temp / name).unlink(missing_ok=True)
        done = subprocess.run([runner, *args], env={**env, **more}, stdin=subprocess.DEVNULL, capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=120)
        asked = [json.loads(line) for line in (temp / "asked.txt").read_text(encoding="utf-8").splitlines()] if (temp / "asked.txt").exists() else []
        return done.returncode, done.stdout + done.stderr, asked

    code, out, _ = start("--version")
    check((code, out) == (0, "Made-up Game Recomp 1.2.3-dev\n"), "AppRun starts it", out)
    code, out, _ = start("--inspect-disc", "--disc", right)
    check((code, out) == (0, "SLES-00000\n"), "and passes its options on", out)
    code, out, _ = start("--prepare", "--data-dir", temp / "told", "--disc", right, "--name", "two  words \"'$x")
    check(code == 0 and json.loads((temp / "told/called.json").read_text()) == {"args": ["--prepare", "--data-dir", str(temp / "told"), "--disc", str(right), "--name", "two  words \"'$x"], "input": ""},
          "every option arrives as it was given", out)
    if not mac:
        code, out, asked = start(DISPLAY="")
        check(code == 1 and "install zenity or kdialog" in out and not asked, "no dialogs and no terminal: it says what to do", out)

    def gone(pid):
        said = subprocess.run(["ps", "-o", "stat=", "-p", str(pid)], capture_output=True, text=True).stdout.strip()
        return not said or said.startswith("Z")

    for kind in ("osascript",) if mac else ("zenity", "kdialog"):
        env["XDG_CURRENT_DESKTOP"] = "KDE" if kind == "kdialog" else "GNOME"  # a real one of the other kind may be there
        stand_in(kind, *(("open",) if mac else ("qdbus",) if kind == "kdialog" else ()))
        rows = lambda *numbers: [str(n) for n in numbers]  # noqa: E731
        if mac:
            rows = lambda *numbers: [{1: "Disc image: not chosen yet", 0: "Start the game"}.get(n, str(n)) for n in numbers]  # noqa: E731
        place = f"Use this folder: {data}" if mac else "0"
        code, out, asked = start(answers=["broken"])
        check(code == 1 and "could not show a question" in out, f"{kind}: a desktop that cannot be reached is no player who says no", out)
        code, out, asked = start(answers=[""])
        check(code == 0 and len(asked) == 1 and not data.exists(), f"{kind}: closed, nothing happens", out + str(asked))
        code, out, asked = start(answers=[*rows(1), str(right), *rows(0), place])
        check(code == 0 and (data / "called.json").exists() and len(asked) == 4 and "Made-up Game Recomp" in " ".join(asked[0]), f"{kind}: the first start", out + str(asked))
        (data / "say.json").write_text(json.dumps({"lines": ["progress 0.10 Compiling <b> & more", "progress 1.00 Ready"], "pause": 0.5}))
        (data / "start.txt").write_text("window = off\n")
        code, out, asked = start(answers=["0"])  # on a Mac the question for the keys that are held
        check(code == 0 and "Ready" in out, f"{kind}: the setup shows how far it is", out)
        if kind == "zenity":
            said = (temp / "bar.txt").read_text() if (temp / "bar.txt").exists() else ""
            check(said == "10\n# Compiling &lt;b&gt; &amp; more\n", "zenity: in its window", said + str(asked))
        elif kind == "kdialog":
            sent = [a[3:] for a in asked if a[0] == "qdbus"]
            check(["Set", "", "value", "10"] in sent and ["setLabelText", "Compiling <b> & more"] in sent and ["close"] in sent, "kdialog: in its window", str(sent))
        else:
            check(any(a[0] == "open" and a[2] == "Terminal" for a in asked), "macOS: in a window of the Terminal", str(asked))
        (data / "say.json").write_text(json.dumps({"code": 1, "log": "The setup stopped: <made up> \"reason\"\n"}))
        code, out, asked = start(answers=["0"])
        check(code == 1 and '<made up> "reason"' in asked[-1][-1], f"{kind}: and why it failed", str(asked))
        (data / "say.json").write_text(json.dumps({"asleep": True}))
        (temp / "answers.txt").write_text("0")
        started = subprocess.Popen([runner], env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        for _ in range(200):
            if (data / "asleep").exists() and (data / "asleep").read_text():
                break
            time.sleep(0.1)
        part = int((data / "asleep").read_text())
        started.send_signal(signal.SIGKILL)
        started.wait()
        for _ in range(100):
            time.sleep(0.1)
            if gone(part):
                break
        check(gone(part), f"{kind}: the program is ended by force: its setup ends too")
        shutil.rmtree(data)
        for file in tools.iterdir():
            if file.name != "python3":
                file.unlink()
    check(not os.stat(package / "support/tools/desktop.py").st_mode & stat.S_IXUSR and not list(package.rglob("__pycache__")), "nothing was written into the package")


def main():
    with tempfile.TemporaryDirectory(prefix="start ü [1] ", ignore_cleanup_errors=True) as name:
        temp = Path(name).resolve()
        right, wrong = image(temp / "right disc.iso", "SLES_000.00"), image(temp / "wrong.iso", "SLES_111.11")
        package = made(temp)
        if not failed:
            first_half(temp, package, right, wrong)
            if os.name != "nt":
                second_half(temp, package, right, wrong)


if __name__ == "__main__":
    main()
    print(f"start program for Linux and macOS: {failed} failed")
    sys.exit(1 if failed else 0)
