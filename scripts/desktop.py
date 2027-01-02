"""The setup of a game on a player's computer: from the disc image to the finished game, and its start. The same for every game.

What belongs to the game comes from its profile: scripts/start_program.py writes game.json from it and puts the engine's source beside it (engine.zip).
docs/start-program.md says what the start program expects. The steps are: look at the disc, fetch the libraries, build the translator, translate the
boot program, compile the game, compile the vector programs, prepare the graphics card. A setup that was closed goes on where it was.

A game that needs more than its profile can say brings a tools/desktop.py of its own, and can use setup_kit.py, together.py and libraries.py in it."""
import argparse
import contextlib
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))  # an isolated Python does not add it
import disc as discs  # noqa: E402
import game_disc  # noqa: E402
import libraries  # noqa: E402
import patience  # noqa: E402
from scratch import scratch  # noqa: E402
import setup_kit as kit  # noqa: E402
import together  # noqa: E402

EXE = ".exe" if os.name == "nt" else ""
RUNNER = "build/ps2run" + EXE
# Never without -ffp-contract=off: joined operations round in another way than the console does.
FLAGS = {"sse2": "-ffp-contract=off", "sse4.1": "-msse4.1 -ffp-contract=off", "avx2": "-mavx2 -ffp-contract=off"}
# What only the compiler needed, in the folder of a build. The runner, its libraries and the compiled vector programs stay.
COMPILED = ("src", "generated", "later", "build/CMakeFiles", "build/CMakeCache.txt", "build/cmake_install.cmake", "build/build.ninja", "build/.ninja_deps", "build/.ninja_log",
            "build/eerecomp", "build/eerecomp.exe", "build/libps2game.a", "build/libps2runtime.a")


def read_game():
    return json.loads((ROOT / "game.json").read_text(encoding="utf-8"))


# --- the disc

class Disc(game_disc.Disc):
    """The image, as the setup uses it"""

    def plain(self, base, bar):
        """The image as the runner reads it. Raw CD sectors are copied once into a plain one, which every build can use."""
        if not self.raw:
            return self.path
        target = base / f"{self.edition['serial']}-{hashlib.sha256(self.elf).hexdigest()[:12]}.iso"
        if not target.is_file():
            bar(0.01, "Converting the disc image")
            discs.to_iso(str(self.path), str(target))
        return target


# --- the build

def best_cpu(compiler):
    """What the compiler says about this computer; sse2 also stands for other processors"""
    macros = subprocess.run([compiler, "-march=native", "-dM", "-E", "-x", "c++", os.devnull], stdin=subprocess.DEVNULL, capture_output=True, text=True).stdout
    return next((name for name, macro in (("avx2", "__AVX2__"), ("sse4.1", "__SSE4_1__")) if re.search(rf"^#define {macro} 1$", macros, re.M)), "sse2")


def build_folder(base, disc, cpu):
    """The folder of the build that belongs to this program of the game, this engine and this compiler. Without a compiler: None twice"""
    compiler = shutil.which(os.environ.get("CXX") or "clang++")
    if not compiler:
        return None, None
    key = hashlib.sha256(disc.elf)
    said = subprocess.check_output([compiler, "--version"], stdin=subprocess.DEVNULL)
    # without the lines that name the compiler's own folder: moved together with it, a finished build stays valid
    key.update(b"\n".join(line.strip() for line in said.splitlines() if not line.startswith((b"InstalledDir:", b"Configuration file:"))))
    key.update(f"{cpu} {os.environ.get('CXXFLAGS', '')}".encode())
    for file in ("engine.zip", "game.json", "entries.txt", "tools/desktop.py", "tools/game_disc.py", "tools/libraries.py"):
        if (ROOT / file).is_file():
            key.update(f"{file} {kit.digest(ROOT / file)}\n".encode())
    return base / key.hexdigest()[:20], compiler


def unpack_engine(build):
    """In one step: a folder with this name is whole."""
    if (build / "src").is_dir():
        return
    fresh = build / "src.new"
    shutil.rmtree(fresh, ignore_errors=True)
    with zipfile.ZipFile(ROOT / "engine.zip") as archive:
        archive.extractall(fresh)
    inner = list(fresh.iterdir())  # the archive holds one folder with the engine's revision in its name
    (inner[0] if len(inner) == 1 else fresh).rename(build / "src")
    shutil.rmtree(fresh, ignore_errors=True)


def forget_old_places(build):
    """CMake writes its own place and that of the sources into the build. When one of them is another now, it has to begin anew; finished objects stay."""
    cache = build / "build/CMakeCache.txt"
    said = cache.read_text(encoding="utf-8", errors="replace") if cache.is_file() else ""
    used, now = re.search(r"^CMAKE_COMMAND:INTERNAL=(.+)$", said, re.M), shutil.which("cmake")
    try:
        same = bool(used) and os.path.samefile(used[1], now)
    except OSError:
        same = False
    if said and (not same or f"CMAKE_HOME_DIRECTORY:INTERNAL={(build / 'src').as_posix()}\n" not in said or not (build / "build/build.ninja").is_file()):
        for name in ("CMakeCache.txt", "build.ninja"):
            (build / "build" / name).unlink(missing_ok=True)


def steps(command, show, env=None):
    """Runs a part of the build. Its lines go into the log, except Ninja's count: show(done from 0 to 1, words) gets that, at most once in two seconds"""
    shown = 0.0
    with together.started(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace", env=env) as part:
        for line in part.stdout:
            step = re.match(r"\[(\d+)/(\d+)\] ", line)
            if not step:
                print(line, end="", flush=True)
            elif time.monotonic() - shown >= 2:
                shown = time.monotonic()
                show(int(step[1]) / int(step[2]), f"{step[1]} of {step[2]}")
        part.wait()
    if part.returncode:
        raise subprocess.CalledProcessError(part.returncode, command)


def translate(build, elf, later):
    """The boot program as C++, and the code that it loads later. Files that did not change keep their time, so that Ninja does not compile them again."""
    fresh, generated = build / "generated.new", build / "generated"
    shutil.rmtree(fresh, ignore_errors=True)
    command = [build / ("build/eerecomp" + EXE), elf, *later, "--out", fresh]
    if (ROOT / "entries.txt").is_file():  # places in the program where code begins that the translator does not find by itself
        command += ["--entries", ROOT / "entries.txt"]
    steps(command, lambda *_: None)
    if not any(fresh.glob("*.cpp")):
        raise RuntimeError("The translator made no code from the game's program")
    generated.mkdir(exist_ok=True)
    made = {file.name for file in fresh.iterdir()}
    for old in list(generated.iterdir()):
        if old.name not in made:
            old.unlink()
    for file in fresh.iterdir():
        if not (generated / file.name).is_file() or (generated / file.name).read_bytes() != file.read_bytes():
            file.replace(generated / file.name)
    shutil.rmtree(fresh)


def compile_game(build, base, disc, compiler, cpu, o, bar):
    bar(0.02, "Unpacking the engine")
    unpack_engine(build)
    third = build / "src/third_party"
    if o.libraries:
        shutil.copytree(o.libraries, third, dirs_exist_ok=True)
    else:
        libraries.provide(third, base / "downloads", lambda part, text: bar(0.02 + 0.08 * part, text))
    elf = build / "game" / disc.program
    elf.parent.mkdir(exist_ok=True)
    elf.write_bytes(disc.elf)
    forget_old_places(build)
    env = dict(os.environ, NINJA_STATUS="[%f/%t] ")
    there = (build / "generated").is_dir() and any((build / "generated").glob("*.cpp"))
    configure = ["cmake", "-S", build / "src", "-B", build / "build", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", f"-DCMAKE_CXX_COMPILER={compiler}",
                 f"-DCMAKE_CXX_FLAGS={' '.join(filter(None, (os.environ.get('CXXFLAGS', ''), FLAGS[cpu])))}", "-DPS2_REQUIRE_SDL2=ON"]
    make = ["cmake", "--build", build / "build", "-j", str(o.jobs), "--target"]
    bar(0.10, "Building the translator")
    if not (build / "build/build.ninja").is_file():
        # with the code of a setup that was closed, if there is any: without it Ninja would take the finished objects for old ones
        steps([*configure, f"-DPS2_GENERATED={(build / 'generated').as_posix() if there else ''}"], lambda *_: None, env)
    steps([*make, "eerecomp"], lambda done, text: bar(0.10 + 0.06 * done, f"Building the translator, {text}"), env)
    bar(0.16, "Translating the game")
    translate(build, elf, disc.later(build / "later", disc.edition["later"]))
    bar(0.18, "Compiling the game")
    steps([*configure, f"-DPS2_GENERATED={(build / 'generated').as_posix()}"], lambda *_: None, env)
    steps([*make, "ps2run"], lambda done, text: bar(0.18 + 0.57 * done, f"Compiling the game, {text}"), env)


# --- the finished runner

def command_of(build, disc, image):
    return [str(build / RUNNER), str(build / "game" / disc.program), "--disc", str(image)]


def environment(game, build, compiler, api="auto"):
    """Nothing that is set on the computer by chance. What is compiled while somebody plays is kept with the build."""
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("PS2_")}
    env.update(PS2_VU_CXX=str(compiler), PS2_VU_LIVE=str(build / "vu"), PS2_EE_LIVE=str(build / "ee"), PS2_IOP_LIVE=str(build / "iop"), PS2_WINDOW_TITLE=game["title"],
               PS2_NO_LOG_COPY="1", **game["environment"])
    if api == "software":
        env["PS2_GS"] = "cpu"
    elif api != "auto":
        env["PS2_GPU_BACKEND"] = api
    return env


def unseen(build, command, env, name, more=(), look=lambda log: None, quiet=3600):
    """Runs the game without a window and returns its log. It sees an empty memory card, never the player's."""
    log = build / f"{name}.log"
    more = list(more)
    with scratch(build, "unseen-") as temp, log.open("wb") as stream:
        if "--frames-dir" in more:
            at = more.index("--frames-dir") + 1
            more[at] = str(Path(temp) / more[at])
            Path(more[at]).mkdir()
        with together.started([*command, "--game-dir", temp, "--quick-dir", temp, "--no-record", "--misses", str(Path(temp) / "misses.txt"), "--memcard", str(Path(temp) / "card.ps2"), *more],
                              env=env, stdout=stream, stderr=subprocess.STDOUT) as part:
            code = patience.wait(part, lambda: look(log), stream, quiet)
    if code:
        raise RuntimeError(f"The game ended with code {code} while it was prepared; see {log}")
    return log.read_text(encoding="utf-8", errors="replace")


def made_so_far(vu, text, known):
    """Vector programs that are finished: those of whole libraries, which the log names, and the files compiled for the next one. Each file is opened once
    only, because Windows cannot delete a file that somebody reads."""
    made = sum(int(n) for n in re.findall(r" new vector programs compiled in [\d.]+ s \((\d+) with", text))
    for file in vu.glob("work-*/src/*.o"):
        try:
            if file not in known:
                known[file] = file.with_suffix(".cpp").read_text(errors="replace").count("(Vu0Regs &r, std::uint8_t *mem) {\n")
            made += known[file]
        except OSError:  # the library is finished and its folder just goes away
            pass
    return made


def prepare_vectors(game, build, command, compiler, jobs, bar):
    """Compiles the vector programs that the boot program holds, and proves that the next start finds them."""
    env = environment(game, build, compiler, "software")
    env.update(PS2_EE_LIVE="0", PS2_IOP_LIVE="0", PS2_VU_PREPARE="boot", PS2_VU_LIVE_DRAIN="1", PS2_VU_LIVE_PRIORITY="normal", PS2_VU_LIVE_DELAY_MS="0", PS2_VU_LIVE_JOBS=str(jobs),
               PS2_VU_LIVE_CHUNK=str(16 * jobs))
    known, shown = {}, 0

    def look(log):
        nonlocal shown
        text = log.read_text(encoding="utf-8", errors="replace")
        asked = re.search(r"\[vu\] (\d+) vector programs to prepare", text)
        total = int(asked[1]) if asked else 0
        made = max(shown, min(made_so_far(build / "vu", text, known), total))
        if made > shown:
            shown = made
            bar(0.75 + 0.20 * made / total, f"Preparing the vector programs, {made} of {total}")
        return made

    (build / "vu").mkdir(exist_ok=True)
    unseen(build, command, env, "prepare-vectors", ("--frames", "1"), look)
    bar(0.95, "Checking the vector programs")
    again = re.search(r"\[vu\] (\d+) vector programs to prepare from .*, (\d+) known already", unseen(build, command, env, "check-vectors", ("--frames", "1")))
    if not again or int(again[1]):
        raise RuntimeError(f"{again[1] if again else 'The'} vector programs were compiled, but the next start did not find them")
    print(f"{again[2]} vector programs ready" if int(again[2]) else "No vector programs were found in the game's program, so they are compiled while you play", flush=True)


def prepare_drive(game, build, command, compiler, jobs, routes, bar):
    """Plays the routes of the profile unseen. Every vector program that runs is compiled and kept, and so is the code that the game loads on the way; the
    next start has to find them. Nothing is drawn, because only the programs count: that takes the most time, and needs no graphics card."""
    env = environment(game, build, compiler, "software")
    env.setdefault("PS2_TEST_DRAW_EVERY", "1000000000")
    env.update(PS2_EE_LIVE_DRAIN="1", PS2_EE_LIVE_JOBS=str(jobs), PS2_VU_LIVE_DRAIN="1", PS2_VU_LIVE_PRIORITY="normal", PS2_VU_LIVE_JOBS=str(jobs))
    known, total, before = {}, sum(route["pictures"] for route in routes), 0
    (build / "vu").mkdir(exist_ok=True)
    ready = None  # programs that are compiled; an interrupted setup left some
    for number, route in enumerate(routes, 1):
        reached, made, news = 0, 0, 0.0

        def look(log):
            nonlocal reached, made, news
            for folder in build.glob("unseen-*/pictures"):
                done = sorted((int(re.sub(r"\D", "", file.stem) or 0), file) for file in folder.glob("*.ppm"))
                reached = max([reached, *(picture for picture, _ in done[-1:])])
                for _, file in done[:-1]:  # the last one can still be open
                    with contextlib.suppress(OSError):
                        file.unlink()
            made = max(made, made_so_far(build / "vu", log.read_text(encoding="utf-8", errors="replace"), known))
            if time.monotonic() - news > 2:
                news = time.monotonic()
                bar(0.75 + 0.19 * (before + min(reached, route["pictures"])) / total, f"Playing the game unseen, picture {before + reached} of {total}" + (f", {made} vector programs" if made else ""))
            return reached, made, len(list((build / "ee").glob("*")))

        more = ["--frames", str(route["pictures"]), "--rtc", str(route["clock"]), "--frames-dir", "pictures", "--frame-every", str(max(50, route["pictures"] // 200))]
        for press in route["presses"]:
            more += ["--axis" if re.match(r"\d+:[rl][xy]:", press) else "--press", press]
        name = f"prepare-drive-{number}"
        text = unseen(build, command, env, name, more, look)
        if f"stopped after {route['pictures']} frames" not in text:
            raise RuntimeError(f"The game stopped early while it was prepared; see {build / name}.log")
        if "did not finish compiling" in text or "building failed" in text:
            raise RuntimeError(f"A vector program could not be compiled; see {build / name}.log")
        if ready is None:
            ready = loaded(text)
        ready += sum(int(n) for n in re.findall(r" (\d+) new vector programs compiled in ", text))
        before += route["pictures"]
    bar(0.95, "Checking the vector programs")
    text = unseen(build, command, env, "check-vectors", ("--frames", "1"))
    if loaded(text) < ready:
        raise RuntimeError(f"{ready} vector programs were compiled, but the next start found {loaded(text)}")
    later = re.search(r" loaded (\d+) translated code windows from ", text)
    print(f"{ready} vector programs ready" + (f", and {later[1]} parts of the code that the game loads later" if later else ""), flush=True)


def loaded(text):
    """Vector programs that a start of the game found compiled"""
    found = re.search(r" loaded (\d+) compiled vector programs from ", text)
    return int(found[1]) if found else 0


def starts(game, build, command, compiler):
    """Whether the game runs at all: one picture, drawn by the processor"""
    env = environment(game, build, compiler, "software")
    env.update(PS2_EE_LIVE="0", PS2_IOP_LIVE="0", PS2_VU_LIVE="0")
    try:
        unseen(build, command, env, "first-start", ("--frames", "1"), quiet=600)
        return True
    except (RuntimeError, OSError, subprocess.SubprocessError):
        return False


def prepare_card(game, build, command, compiler, api):
    """Lets the graphics driver compile the game's shaders now and not behind a black window at the first start. Never a reason to fail."""
    env = environment(game, build, compiler, api)
    env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", PS2_NO_SDL_PICTURE="1", PS2_EE_LIVE="0", PS2_IOP_LIVE="0")  # no window, but the card draws
    if sys.platform == "darwin":
        env["PS2_SDL_RENDERER"] = "1"  # SDL has no Metal window without a screen; the card's programs are made all the same
    try:
        text = unseen(build, command, env, "prepare-card", ("--window", "--frames", "2"), quiet=180)
    except (RuntimeError, OSError, subprocess.SubprocessError) as error:
        print(f"The graphics card was not prepared, so the first start can take longer: {kit.reason(error)}", flush=True)
        return
    if "using the software renderer" in text:
        print("No graphics card could be used. The processor will draw the picture, which is too slow for most games", flush=True)
    else:
        print("Graphics card ready", flush=True)


def clean(o, game, build, command, compiler, bar=lambda part, text: None):
    """Once for every finished game: deletes what only the compiler needed. The game is ready before this begins, and stays so whatever happens here."""
    note = build / "cleaned.txt"
    if note.exists():
        return
    bar(0.98, "Deleting what only the setup needed")
    for rest in build.glob("unseen-*"):
        shutil.rmtree(rest, ignore_errors=True)
    gone = kit.drop(build, COMPILED, lambda: starts(game, build, command, compiler))
    if not gone:
        print("The files of the compiler stay, because the game did not start without them", flush=True)
    portable = (o.data_dir / "cache/portable").resolve()
    if os.name == "nt" and portable in Path(compiler).resolve().parents:  # the tools of the start program, not a compiler of the system
        import tidy_tools  # only the package for Windows has it
        tidy_tools.tools(portable, o.setup_dir / "downloads")
    try:
        note.write_text("done\n" if gone else "the files of the compiler are needed\n")
    except OSError:
        pass  # a full drive; the next start tries again


def prepare(o, game, bar):
    """The finished game: its folder, the command that starts it, its compiler"""
    disc, base = Disc(o.disc, game), o.setup_dir

    def place():
        compiler = shutil.which(os.environ.get("CXX") or "clang++")
        cpu = best_cpu(compiler) if o.cpu == "auto" and compiler else o.cpu
        return cpu, *build_folder(base, disc, cpu)

    linux = sys.platform == "linux"
    if linux:
        import linux_tools  # only the package for Linux has it
        linux_tools.use(base)
    cpu, build, compiler = place()
    if build and kit.finished(build, RUNNER, f"game/{disc.program}"):
        print("Using the finished game", flush=True)
        command = command_of(build, disc, disc.plain(base, bar))
        if not o.direct:
            clean(o, game, build, command, compiler)
        return build, command, compiler
    if o.direct:
        raise RuntimeError("The game is not set up yet, or its files were changed. Start it once without --direct")
    if os.environ.get(game["variable"] + "_TOOLS") == "tidied":
        raise kit.ToolsGone
    if linux:
        linux_tools.provide(base, lambda part, text: bar(0.02 * part, text))
        cpu, build, compiler = place()
    missing = [name for name, there in (("Clang (clang++)", compiler), ("CMake", shutil.which("cmake")), ("Ninja", shutil.which("ninja"))) if not there]
    if sys.platform == "darwin" and not shutil.which("sdl2-config") and not Path("/Library/Frameworks/SDL2.framework").exists():
        missing.append("SDL2")
    if missing:
        how = ". With Homebrew (brew.sh) the command is: brew install cmake ninja sdl2" if sys.platform == "darwin" else ""
        raise RuntimeError(f"This system lacks {', '.join(missing)}. The setup needs them to compile the game{how}")
    bar(0.0, f"Setting up {game['title']}, {disc.edition['serial']}")
    build.mkdir(exist_ok=True)
    kit.begin(build)
    (build / "cleaned.txt").unlink(missing_ok=True)
    for rest in build.glob("unseen-*"):
        shutil.rmtree(rest, ignore_errors=True)
    image = disc.plain(base, bar)
    compile_game(build, base, disc, compiler, cpu, o, bar)
    command = command_of(build, disc, image)
    bar(0.75, "Starting the game once, unseen")
    boot, routes = disc.edition["vectors"] == "boot", disc.edition["drive"]
    if boot or routes:
        share = 0.3 if boot and routes else 0.0  # of the bar from 0.75 to 0.95, for the vector programs of the boot program
        try:
            if boot:
                prepare_vectors(game, build, command, compiler, o.jobs, (lambda part, text: bar(0.75 + share * (part - 0.75), text)) if routes else bar)
            if routes:
                prepare_drive(game, build, command, compiler, o.jobs, routes, lambda part, text: bar(0.95 - (1 - share) * (0.95 - part), text))
        except (RuntimeError, OSError, subprocess.SubprocessError) as error:
            if not starts(game, build, command, compiler):
                raise
            print(f"The vector programs were not all prepared: {kit.reason(error)}. The game compiles the rest while you play and can stutter then", flush=True)
    elif not starts(game, build, command, compiler):
        raise RuntimeError(f"The game does not start; see {build / 'first-start.log'}")
    if o.api != "software":
        bar(0.96, "Preparing the graphics card")
        prepare_card(game, build, command, compiler, o.api)
    kit.finish(build, [build / RUNNER, build / "game" / disc.program, *(build / "build").glob("*.dll")])
    kit.only(base, build)
    clean(o, game, build, command, compiler, bar)
    bar(1.0, "Ready")
    return build, command, compiler


def play(o, game, build, command, compiler):
    data = o.data_dir
    logs = data / "logs"
    logs.mkdir(parents=True, exist_ok=True)
    for old in sorted(logs.glob("game-*.log"))[:-9]:
        old.unlink(missing_ok=True)
    env = environment(game, build, compiler, o.api)
    env.update(PS2_KEYS=str(data / "keys.ini"), PS2_PAD_PROFILE=o.controls)
    (build / "play").mkdir(exist_ok=True)
    more = ["--game-dir", str(build / "play"), "--quick-dir", str(data), "--fullscreen" if o.fullscreen else "--window"]
    if not o.no_card:
        more += ["--memcard", str(data / game["card"])]
    if o.frames:
        more += ["--frames", str(o.frames), "--no-record"]
    log = logs / time.strftime("game-%Y%m%d-%H%M%S.log")
    print(f"Log: {log}", flush=True)
    with log.open("wb") as stream:
        code = subprocess.run([*command, *more], env=env, cwd=data, stdin=subprocess.DEVNULL, stdout=stream, stderr=subprocess.STDOUT).returncode
    if code == kit.RUNNING:
        raise kit.Running
    if code:
        raise RuntimeError(f"The game ended with an error ({code}); see {log}")


def options(game):
    p = argparse.ArgumentParser(description=f"Sets up and starts {game['title']} from your own disc image.")
    p.add_argument("--disc", type=Path, help="your disc image; default: the one of the last start without options")
    p.add_argument("--data-dir", type=Path, default=Path(os.environ.get(game["variable"] + "_DATA") or ROOT / "data"), help="memory card, keys, quick saves, logs")
    p.add_argument("--setup-dir", type=Path, help="the compiled game; default: cache/setup in the folder of the data")
    mode = p.add_mutually_exclusive_group()
    mode.add_argument("--inspect-disc", action="store_true", help="only check the disc image")
    mode.add_argument("--prepare", action="store_true", help="set the game up without starting it")
    mode.add_argument("--direct", action="store_true", help="start a finished game, never build")
    p.add_argument("--jobs", type=int, default=kit.compile_jobs(), help="compilers at the same time")
    p.add_argument("--cpu", choices=("auto", *FLAGS), default="auto", help="instructions the game may use; auto takes the best of this computer")
    p.add_argument("--api", choices=("auto", "vulkan", "dx12", "software"), default="auto")
    p.add_argument("--controls", choices=("classic", "racing-triggers", "wheel"), default="classic")
    p.add_argument("--fullscreen", action="store_true")
    p.add_argument("--no-card", action="store_true")
    p.add_argument("--frames", type=int, help="end after so many pictures")
    p.add_argument("--libraries", type=Path, help="for developers: take the engine's libraries from this folder, a third_party, instead of downloading them")
    o = p.parse_args()
    if o.jobs < 1 or o.frames is not None and o.frames < 1:
        p.error("--jobs and --frames take positive numbers")
    o.data_dir = o.data_dir.resolve()
    o.setup_dir = (o.setup_dir or o.data_dir / "cache/setup").resolve()
    if not o.disc:
        try:  # the start program writes down the image that the player chose
            o.disc = Path((o.data_dir / "disc.txt").read_text(encoding="utf-8-sig").strip())
        except (OSError, ValueError):
            p.error("no disc image is known yet: add --disc IMAGE")
    if not o.disc.is_file():
        raise kit.WrongDisc(f"There is no disc image at {o.disc}")
    o.disc = o.disc.resolve()
    return o


def main():
    game = read_game()

    def work():
        o = options(game)
        if o.inspect_disc:
            print(Disc(o.disc, game).edition["serial"])
            return
        bar = kit.Bar(os.environ.get(game["variable"] + "_SETUP_FROM"))
        with kit.holding(o.setup_dir):
            if o.direct:
                ready = prepare(o, game, bar)
            else:
                with kit.Log(o.data_dir / "logs", f"{game['title']} {game['version']}"):
                    ready = prepare(o, game, bar)
            together.let_go()
            if not o.prepare:
                play(o, game, *ready)

    kit.run(game["title"], "--prepare" in sys.argv, work)


if __name__ == "__main__":
    main()
