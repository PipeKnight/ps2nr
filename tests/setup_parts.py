"""What every game's setup shares: scripts/setup_kit.py and scripts/together.py. Made-up setups are started, refused, ended by force and read back."""
import errno
import io
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time
from unittest import mock

SCRIPTS = Path(__file__).resolve().parents[1] / "scripts"
sys.path.insert(0, str(SCRIPTS))
import patience  # noqa: E402
import setup_kit as kit  # noqa: E402
import together  # noqa: E402

failed = 0


def check(ok, what, more=""):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else f"\n{more}")


def until(what, seconds=30):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if what():
            return True
        time.sleep(0.05)
    return False


# A part of the setup that has a part of its own, in a group of its own as Ninja's compilers are. Both write a sign of life ten times a second, for a
# minute at most. With "talk" they print as well.
PART = """
import os, subprocess, sys, time
name, talk = sys.argv[1], "talk" in sys.argv
if "inner" not in sys.argv:
    subprocess.Popen([sys.executable, "-c", open(sys.argv[2]).read(), name + "-inner", sys.argv[2], "inner", *(["talk"] if talk else [])], start_new_session=True)
for _ in range(600):
    with open(name, "a") as f:
        f.write(".")
    if talk:
        print("a line", flush=True)
    time.sleep(0.1)
"""
SETUP = f"""
import os, pathlib, subprocess, sys
sys.path.insert(0, {str(SCRIPTS)!r})
import setup_kit as kit, together
mode, folder = sys.argv[1], pathlib.Path(sys.argv[2])
part = [sys.executable, str(folder / "part.py"), str(folder / mode), str(folder / "part.py")]
def work():
    with kit.holding(folder / "cache/setup"):
        if mode == "play":
            print("playing", flush=True)
            sys.stdin.read()
            return
        with kit.Log(folder / "logs", "Some Game 1.0.0"):
            bar = kit.Bar(os.environ.get("SOME_GAME_SETUP_FROM"))
            bar(0.5, "Half of it")
            if mode == "quiet":
                with together.started(part) as running:
                    running.wait()
            if mode == "talk":
                with together.started([*part, "talk"], stdout=subprocess.PIPE) as running:
                    for line in running.stdout:
                        pass
            if mode == "editor":
                together.run([sys.executable, "-c", ""])
            if mode == "wrong":
                raise kit.WrongDisc("This is Another Game,\\nSLES-00001")
            if mode == "tools":
                raise kit.ToolsGone
            if mode == "broken":
                together.run([sys.executable, "-c", "import sys; sys.exit(9)"])
        if mode == "editor":
            together.let_go()
            subprocess.Popen(part, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            while not (folder / "editor-inner").exists():
                pass
kit.run("Some Game", "--prepare" in sys.argv, work)
"""

with tempfile.TemporaryDirectory(prefix="setup ü [1] ", ignore_cleanup_errors=True) as temp:
    folder = Path(temp).resolve()
    (folder / "part.py").write_text(PART, encoding="utf-8")
    (folder / "setup.py").write_text(SETUP, encoding="utf-8")
    environment = {k: v for k, v in os.environ.items() if k != "SOME_GAME_SETUP_FROM"}

    def start(mode, *more, **options):
        return subprocess.Popen([sys.executable, "-X", "utf8", "-B", folder / "setup.py", mode, folder, *more], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                text=True, encoding="utf-8", env={**environment, **options})

    def whole(mode, *more, **options):
        with start(mode, *more, **options) as part:
            out, errors = part.communicate(timeout=120)
        return part.returncode, out, errors

    def last_log():
        logs = sorted((folder / "logs").glob("setup-*.log"), key=lambda p: p.stat().st_mtime_ns)
        return logs[-1].read_text(encoding="utf-8") if logs else ""

    def size(name):
        return (folder / name).stat().st_size if (folder / name).exists() else 0

    def still(*names):
        """Whether none of them gives a sign of life any more"""
        before = [size(n) for n in names]
        time.sleep(1)
        return before == [size(n) for n in names]

    # exit codes, lines and log
    code, out, errors = whole("good")
    log = last_log()
    check(code == 0 and "progress 0.50 Half of it" in out and not errors, "a setup that works", out + errors)
    check(log.startswith("Some Game 1.0.0, setup, ") and "processors" in log and "progress 0.50 Half of it" in log and kit.STOPPED not in log, "its log", log)
    check(str(folder) not in log and os.environ.get("USERNAME", os.environ.get("USER", "-nobody-")) not in log.split("\n")[1], "and nothing in it names the player", log)
    code, out, _ = whole("good", SOME_GAME_SETUP_FROM="0.2")
    check("progress 0.60 Half of it" in out, "the bar goes on where the download of the tools ended", out)
    code, out, errors = whole("wrong", "--prepare")
    check(code == 1 and "wrong-input game This is Another Game, SLES-00001\n" in out and errors.strip().endswith("SLES-00001"), "a wrong disc, for a launcher, in one line", out + errors)
    check(last_log().split("\n")[-3].startswith(kit.STOPPED + "This is Another Game"), "and its log ends with the reason", last_log())
    code, out, _ = whole("wrong")
    check(code == 1 and "wrong-input" not in out, "a wrong disc without a launcher", out)
    code, out, errors = whole("broken")
    check(code == 1 and "ended with code 9" in errors and last_log().rstrip().split("\n")[-1].startswith(kit.STOPPED), "a part that fails", errors + last_log())
    before = len(list((folder / "logs").iterdir()))
    (folder / "logs").rename(folder / "logs-before")
    code, _, _ = whole("tools")
    check(code == 8 and not list((folder / "logs").iterdir()), "tools that were deleted: code 8, and no log of a failure")
    for old in (folder / "logs-before").iterdir():
        old.rename(folder / "logs" / old.name)

    # a second start
    with start("play") as first:
        first.stdout.readline()
        began = time.monotonic()
        code, _, errors = whole("good")
        check(code == 3 and "already running" in errors and time.monotonic() - began < 15, "a second start ends with 3, soon", f"{code} {errors}")
        check(len(list((folder / "logs").iterdir())) == before, "and writes no log")
        first.kill()
    check(whole("good")[0] == 0, "after an end by force the next one starts")

    # closed by force: nothing goes on
    for mode, what in (("quiet", "a setup ended by force takes its parts with it"), ("talk", "also when it reads their lines")):
        with start(mode) as part:
            check(until(lambda: size(mode) and size(mode + "-inner")), f"{mode}: the part and its own part run")
            part.kill()
        check(until(lambda: still(mode, mode + "-inner"), 20), what)
    with start("quiet") as part:
        size_before = size("quiet")
        until(lambda: size("quiet") > size_before)
        if os.name != "nt":  # Ctrl+C
            part.send_signal(signal.SIGINT)
            part.communicate(timeout=30)
            check(part.returncode == 1 and still("quiet", "quiet-inner") and kit.STOPPED + "It was interrupted" in last_log(), "Ctrl+C ends everything and says so in the log", last_log())
        part.kill()
    code, _, errors = whole("editor")
    check(code == 0 and not still("editor", "editor-inner"), "an editor opened from the game stays when the game has ended", errors)
    check(until(lambda: still("quiet", "quiet-inner", "talk", "talk-inner"), 20), "nothing else does")

    # a part that hangs, in the words of the player's log
    try:
        with together.started([sys.executable, "-c", "import time; time.sleep(60)"]) as part:
            patience.wait(part, quiet=1)
        words = ""
    except subprocess.TimeoutExpired as error:
        words = kit.reason(error)
    check(part.poll() is not None and words.startswith(Path(sys.executable).name) and "nothing new" in words, "a part that hangs is ended", words)

    # the finished build
    build = folder / ("ab" * 10)
    (build / "build").mkdir(parents=True)
    program, library, objects = build / "build/game", build / "build/a.lib", build / "build/objects"
    program.write_text("game"), library.write_text("library")
    objects.mkdir(), (objects / "one.o").write_text("one")
    check(not kit.finished(build), "a build without its list is not finished")
    kit.finish(build, [program, library])
    check(kit.finished(build) and kit.finished(build, "build/game") and not kit.finished(build, "build/other"), "the list of its files")
    library.write_text("librarY")
    check(not kit.finished(build), "one letter changed in a file")
    library.unlink()
    check(not kit.finished(build), "a file is missing")
    library.write_text("library")
    for wrong in ("", "{}", "[]", "3", '{"build/game": 5}', '{"build/game'):
        keep = (build / "ready.json").read_text()
        (build / "ready.json").write_text(wrong)
        check(not kit.finished(build), f"a damaged list: {wrong!r}")
        (build / "ready.json").write_text(keep)

    asked = []
    check(not kit.drop(build, ["build/objects", "build/none"], lambda: asked.append(objects.exists())) and asked == [False] and (objects / "one.o").read_text() == "one" and not (build / "spare").exists(),
          "the game does not start without the compiler's files: they come back")
    (build / "spare/build").mkdir(parents=True)
    objects.rename(build / "spare/build/objects")  # a crash after the first half
    check(kit.drop(build, ["build/objects"], lambda: True) and not objects.exists() and not (build / "spare").exists() and not (build / "spent").exists(), "an interrupted clean-up is finished later")
    check(kit.finished(build), "and the build is still finished")
    (build / "spare").mkdir()
    kit.begin(build)
    check(not kit.finished(build) and not (build / "spare").exists() and program.exists(), "a new try begins without the list")

    for name in ("cd" * 10, "cd" * 9, "downloads"):
        (folder / name).mkdir()
    kit.only(folder, build)
    check(build.is_dir() and not (folder / ("cd" * 10)).exists() and (folder / ("cd" * 9)).is_dir() and (folder / "downloads").is_dir() and (folder / "logs").is_dir(), "other builds are deleted, nothing else")

# the bar, the number of compilers, errors in words
with mock.patch("sys.stdout", io.StringIO()) as out:
    bar = kit.Bar("0.2")
    for part in (0, 0.5, 0.25, 1, 7):
        bar(part, "a\nb")
check(out.getvalue() == "".join(f"progress {p} a b\n" for p in ("0.20", "0.60", "0.60", "1.00", "1.00")), "the bar never goes back", out.getvalue())
check([kit.Bar(text).start for text in (None, "", "nonsense", "nan", "-1", "5")] == [0, 0, 0, 0, 0, 0.9], "a start of the bar that makes no sense")
GB = 1 << 30
check([kit.compile_jobs(m, p) for m, p in ((16 * GB, 16), (16 * GB, 4), (GB, 16), (GB // 4, 16), (0, 4))] == [6, 4, 2, 1, 4], "compilers at the same time")
check(sys.platform == "darwin" or 64 << 20 < (kit.free_memory() or 0) < 1 << 50, "the free memory of this computer", str(kit.free_memory()))
check("full" in kit.reason(OSError(errno.ENOSPC, "No space")) and kit.reason(ValueError()) == "ValueError" and kit.reason(RuntimeError("plain words")) == "plain words", "errors in words")
print(f"setup parts: {failed} failed")
sys.exit(1 if failed else 0)
