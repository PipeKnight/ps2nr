"""Reads and checks a game's profile, profiles/GAME.toml: what the game is called, how its discs are recognised, whose achievements it may use.

    python scripts/game_profile.py                  checks every profile in profiles/
    python scripts/game_profile.py my-game.toml     checks one file, for a game that is not in ps2nr yet

A profile says what is known about a game. It does not switch features on and cannot claim that one works. Code that only one game needs
stays in profiles/GAME.diff. An almost empty profile is enough:

    schema = 1
    game = "example-game"            # lower case, the file's name
    title = "Example Game"
    genre = "racing"                 # optional; leave it out for any other kind of game

    [achievements]                   # optional: the game's number at RetroAchievements, or else the exact titles it has there
    id = 12345                       #   (letters and digits only). Without this the game's own name is the only title.

    [[disc]]                         # one for each edition
    serial = "SLES-00000"
    boot = "SLES_000.00"             # optional: the boot program's name where it does not follow from the serial
    also = ["LOADER.00"]             # optional: further programs that start the same edition, such as the language menu of a repacked disc
    vectors = "boot"                 # how a setup finds this edition's vector programs, so that none is compiled while the player drives:
                                     #   boot    in the boot program (PS2_VU_PREPARE=boot). Try this first; the log says how many it holds.
                                     #   drive   the setup plays this edition unseen and keeps what ran; nothing is known about other scenes
                                     #   own     the game's setup has a finder of its own and hands over a folder (PS2_VU_PREPARE=FOLDER)
                                     #   none    the game sends no programs to the vector units
                                     # A game that is not in ps2nr yet gets no SDK without it. PS2_VU_STRICT=1 proves it with the disc.
    tested = ["1.00"]                # optional: versions that were really played. Without it the edition is recognised, nothing more.

    [start]                          # optional: the start program (scripts/start_program.py). Without a line its value follows from the title:
    title = "Example Game Recomp"    #   the program's name
    folder = "ExampleGameRecomp"     #   the folder with the game's files. Once players have the game, this and the card's name must never change
    card = "ExampleGame.ps2"         #   the memory card's file
    variable = "EXAMPLE_GAME"        #   begins the names of the game's environment variables
    id = "org.example.ExampleGame"   #   the program's name for the desktops of Linux and macOS
    images = ["iso"]                 #   the kinds of disc images it takes: iso, bin, mdf, img
    note = "More is under F1."       #   a few words under the settings of the start window
    space = [2560, 512]              #   MB that the setup needs, and that stay afterwards

    [setup]                          # optional, for the setup that every game shares (scripts/desktop.py):
    environment = { PS2_PAD_PEDAL_RANGE = "22-97,22-97" }   # switches of the engine that this game needs

    programs = ["MAIN.ELF"]          #   optional: programs on the disc that the boot program starts (LoadExecPS2), so that they are translated as well

    [[setup.drive]]                  # for editions with vectors = "drive", and others that are named: what the setup plays unseen. Code that the game
                                     # unpacks in memory is found this way too. Several tables are played one after another
    pictures = 15000                 #   how long
    presses = ["1150:cross:12", "9000:lx:255:40"]   # PICTURE:BUTTON:PICTURES, or PICTURE:STICK:VALUE:PICTURES, as ps2run --press and --axis take them
    clock = 17000                    #   optional: the console's clock at the start (ps2run --rtc). Record the route with the same one
    discs = ["SLES-00000"]           #   optional: for these editions, instead of all with vectors = "drive"

    [[start.setting]]                # optional: a setting of this game's own setup, beside those that every game has
    name = "controls"
    label = "Controls"
    choices = [["Controller"], ["Steering wheel and pedals", "--controls wheel"]]   # words, and the options for the setup; the first one counts at first
"""
from pathlib import Path
import re
import sys
import tomllib

ROOT = Path(__file__).resolve().parents[1]
GENRES = {"racing"}
FIELDS = {"schema": int, "game": str, "title": str, "genre": str, "achievements": dict, "disc": list, "start": dict, "setup": dict}
ACHIEVEMENTS = {"id": int, "names": list}
DISC = {"serial": str, "boot": str, "also": list, "vectors": str, "tested": list}
VECTORS = ("boot", "drive", "own", "none")
START = {"title": str, "folder": str, "card": str, "variable": str, "id": str, "images": list, "note": str, "space": list, "setting": list}
SETUP = {"environment": dict, "drive": list, "programs": list}
DRIVE = {"pictures": int, "presses": list, "clock": int, "discs": list}
BUTTON = "(?:select|l3|r3|start|up|right|down|left|l2|r2|l1|r1|triangle|circle|cross|square|lup|ldown|lleft|lright)"
PRESS = re.compile(rf"(?:p[1-4]:)?(\d+):{BUTTON}(?:\+{BUTTON})*:\d+|(\d+):[rl][xy]:(?:\d|\d\d|1\d\d|2[0-4]\d|25[0-5]):\d+")
SETTING = {"name": str, "label": str, "choices": list}
IMAGES = ("iso", "bin", "mdf", "img")


class ProfileError(ValueError):
    pass


def fields(where, table, known):
    for key, value in table.items():
        if key not in known:
            raise ProfileError(f"{where}: unknown field {key!r} (known: {', '.join(known)})")
        if type(value) is not known[key]:  # not isinstance: true is no number here
            raise ProfileError(f"{where}: {key} has to be of type {known[key].__name__}, not {type(value).__name__}")


def boot_of(serial):
    """SLES-51191 -> SLES_511.91, the name nearly every disc uses"""
    return f"{serial[:4]}_{serial[5:8]}.{serial[8:]}"


def words(text):
    """Whether text can stand in a line of the start window"""
    return isinstance(text, str) and bool(text.strip()) and text.isprintable() and "|" not in text


def start_of(raw, game, title, where):
    """What the start program needs, with every default filled in. given: whether the profile says anything about it"""
    where = f"{where}, [start]"
    table = raw.get("start", {})
    fields(where, table, START)
    plain = re.sub(r"[^A-Za-z0-9]", "", title)[:32]
    got = {"title": title + " Recomp", "folder": plain + "Recomp", "card": plain + ".ps2", "variable": re.sub(r"^(?=[0-9])", "GAME_", game.upper().replace("-", "_")), "id": "ps2nr." + plain, "images": ["iso"], "note": "",
           "space": [2560, 512], "setting": [], **table, "given": "start" in raw}
    if not plain and not {"folder", "card"} <= table.keys():
        raise ProfileError(f"{where}: the title has no plain letters to make names from: give folder and card")
    if not words(got["title"]):
        raise ProfileError(f"{where}: title is empty or holds a character that cannot be shown")
    if not re.fullmatch(r"[A-Za-z0-9]([A-Za-z0-9 ._-]{0,38}[A-Za-z0-9_-])?", got["folder"]):
        raise ProfileError(f"{where}: folder = {got['folder']!r} is no name for a folder on every drive (letters, digits, spaces, . _ -)")
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9 _-]{0,38}\.ps2", got["card"]):
        raise ProfileError(f"{where}: card = {got['card']!r} has to look like ExampleGame.ps2")
    if not re.fullmatch(r"[A-Z][A-Z0-9_]*", got["variable"]):
        raise ProfileError(f"{where}: variable = {got['variable']!r} has to look like EXAMPLE_GAME")
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9-]*(\.[A-Za-z0-9-]+)+", got["id"]):
        raise ProfileError(f"{where}: id = {got['id']!r} has to look like org.example.ExampleGame")
    if not got["images"] or any(kind not in IMAGES for kind in got["images"]) or len(set(got["images"])) != len(got["images"]):
        raise ProfileError(f"{where}: images are some of {', '.join(IMAGES)}, each once")
    if not got["note"].replace("\n", "").isprintable():
        raise ProfileError(f"{where}: note holds a character that cannot be shown")
    if len(got["space"]) != 2 or not all(type(mb) is int for mb in got["space"]) or not 0 < got["space"][1] <= got["space"][0]:
        raise ProfileError(f"{where}: space = [MB for the setup, MB that stay], the first one the larger")
    seen = set()
    for setting in got["setting"]:
        if not isinstance(setting, dict):
            raise ProfileError(f"{where}: setting has to be a [[start.setting]] table")
        fields(f"{where}, setting", setting, SETTING)
        name, choices = setting.get("name", ""), setting.get("choices", [])
        if not re.fullmatch(r"[a-z][a-z0-9_]*", name) or name == "window" or name in seen:
            raise ProfileError(f"{where}: the name {name!r} of a setting is missing, taken, or not in lower case")
        seen.add(name)
        if not words(setting.get("label")) or len(choices) < 2 or not all(isinstance(c, list) and len(c) in (1, 2) and words(c[0]) for c in choices):
            raise ProfileError(f"{where}, {name}: needs a label and two or more choices, each [words] or [words, options]")
        if any(len(c) == 2 and not (isinstance(c[1], str) and re.fullmatch(r"--[a-z0-9-]+( [^\s|\"]+)*", c[1])) for c in choices):
            raise ProfileError(f"{where}, {name}: options look like \"--controls wheel\"")
        if len({c[1] if len(c) == 2 else "" for c in choices}) != len(choices):
            raise ProfileError(f"{where}, {name}: two choices with the same options")
    return got


def setup_of(raw, discs, where):
    """What the shared setup gives to the engine"""
    table = raw.get("setup", {})
    fields(f"{where}, [setup]", table, SETUP)
    environment = table.get("environment", {})
    for name, value in environment.items():
        if not re.fullmatch(r"PS2_[A-Z0-9_]+", name) or not isinstance(value, str) or not value or not value.isprintable():
            raise ProfileError(f"{where}, [setup]: environment holds switches of the engine such as PS2_LATE_DEPTH_AGE = \"1\", not {name} = {value!r}")
    drives = []
    for at, drive in enumerate(table.get("drive", []), 1):
        here = f"{where}, drive {at}"
        if not isinstance(drive, dict):
            raise ProfileError(f"{here}: has to be a [[setup.drive]] table")
        fields(here, drive, DRIVE)
        pictures, presses, known = drive.get("pictures", 0), drive.get("presses", []), [d["serial"] for d in discs if d["vectors"] == "drive"]
        if pictures < 2 or drive.get("clock", 0) < 0:
            raise ProfileError(f"{here}: pictures says how long the game is played, and clock is no negative number")
        for press in presses:
            form = PRESS.fullmatch(press) if isinstance(press, str) else None
            if not form or int(form[1] or form[2]) >= pictures:
                raise ProfileError(f"{here}: {press!r} is no press such as 1150:cross:12 or 9000:lx:255:40 before picture {pictures}")
        mine = drive.get("discs", known)
        if not mine or not all(serial in [d["serial"] for d in discs] for serial in mine):
            raise ProfileError(f"{here}: discs has to name editions of this profile. Without it the route is for those with vectors = \"drive\"")
        drives.append({"pictures": pictures, "presses": presses, "clock": drive.get("clock", 17000), "discs": mine})
    programs = table.get("programs", [])
    for name in programs:
        if not isinstance(name, str) or not re.fullmatch(r"(?:[A-Za-z0-9_]{1,31}/)*[A-Za-z0-9_]+\.?[A-Za-z0-9_]*", name):
            raise ProfileError(f"{where}, [setup]: programs holds files on the disc such as \"DATA/MAIN.ELF\", not {name!r}")
    last = [name.split("/")[-1].upper() for name in programs]
    if len(set(last)) != len(last):
        raise ProfileError(f"{where}, [setup]: two programs have the same file name, and the engine knows them by that alone")
    return {"environment": environment, "drive": drives, "programs": programs}


def parse(text, name):
    """The checked profile as a dict with every default filled in. name: the file's name without .toml"""
    where = f"{name}.toml"
    try:
        raw = tomllib.loads(text)
    except tomllib.TOMLDecodeError as error:
        raise ProfileError(f"{where}: {error}") from None
    if raw.get("schema") != 1:
        raise ProfileError(f"{where}: schema = 1 is the only one this version reads, not {raw.get('schema')!r}")
    fields(where, raw, FIELDS)
    for key in "game", "title":
        if not raw.get(key, "").strip():
            raise ProfileError(f"{where}: {key} is missing")
    game = raw["game"]
    if game != name or not re.fullmatch(r"[a-z0-9]+(-[a-z0-9]+)*", game):
        raise ProfileError(f"{where}: game = {game!r} has to be the file's name, in lower case with single hyphens")
    if not raw["title"].isprintable():
        raise ProfileError(f"{where}: the title holds a character that cannot be shown")
    genre = raw.get("genre", "")
    if "genre" in raw and genre not in GENRES:
        raise ProfileError(f"{where}: unknown genre {genre!r} (known: {', '.join(sorted(GENRES))}; leave it out for any other)")

    mine = raw.get("achievements", {})
    fields(f"{where}, [achievements]", mine, ACHIEVEMENTS)
    if len(mine) == 2 or "achievements" in raw and not mine:
        raise ProfileError(f"{where}, [achievements]: give the id or the names, one of the two")
    if "id" in mine and mine["id"] <= 0:
        raise ProfileError(f"{where}, [achievements]: id has to be above 0")
    names = mine.get("names", [game.replace("-", "")])
    if not names or len(set(map(str, names))) != len(names) or not all(isinstance(n, str) and re.fullmatch(r"[a-z0-9]+", n) for n in names):
        raise ProfileError(f"{where}, [achievements]: names are different titles in lower case, letters and digits only")

    discs, seen = [], {}
    for at, disc in enumerate(raw.get("disc", []), 1):
        here = f"{where}, disc {at}"
        if not isinstance(disc, dict):
            raise ProfileError(f"{here}: has to be a [[disc]] table")
        fields(here, disc, DISC)
        serial = disc.get("serial", "")
        if not re.fullmatch(r"[A-Z]{4}-[0-9]{5}", serial):
            raise ProfileError(f"{here}: serial = {serial!r} has to look like SLES-51191")
        boot = disc.get("boot", boot_of(serial))
        also = disc.get("also", [])
        for name in boot, *also:
            if not isinstance(name, str) or not re.fullmatch(r"[A-Z0-9_.]{1,31}", name):
                raise ProfileError(f"{here}: {name!r} is no name of a program on a disc")
        vectors = disc.get("vectors", "")
        if "vectors" in disc and vectors not in VECTORS:
            raise ProfileError(f"{here}: unknown vectors {vectors!r} (known: {', '.join(VECTORS)})")
        tested = disc.get("tested", [])
        if not all(isinstance(v, str) and re.fullmatch(r"[0-9]\.[0-9]{2}", v) for v in tested) or len(set(tested)) != len(tested):
            raise ProfileError(f"{here}: tested lists versions such as \"1.00\", each once")
        for what in serial, boot, *also:
            if what in seen:
                raise ProfileError(f"{here}: {what} is already disc {seen[what]}")
            seen[what] = at
        discs.append({"serial": serial, "boot": boot, "also": also, "vectors": vectors, "tested": tested})
    return {"game": game, "title": raw["title"], "genre": genre, "achievement_id": mine.get("id", 0), "achievement_names": names, "discs": discs,
            "start": start_of(raw, game, raw["title"], where), "setup": setup_of(raw, discs, where)}


def unprepared(profile):
    """The editions whose vector programs nobody has said how to find. Their players would see the picture stutter while they are compiled."""
    return [disc["serial"] for disc in profile["discs"] if not disc["vectors"]]


def load(path):
    path = Path(path)
    return parse(path.read_text(encoding="utf-8"), path.name.removesuffix(".toml"))


def main(paths):
    failed = 0
    paths = [Path(p) for p in paths] or sorted((ROOT / "profiles").glob("*.toml"))
    for path in paths:
        try:
            profile = load(path)
        except (OSError, UnicodeDecodeError, ProfileError) as error:
            failed += 1
            print(error, file=sys.stderr)
            continue
        played = sum(bool(d["tested"]) for d in profile["discs"])
        open_ones = unprepared(profile)
        print(f"{profile['game']}: {profile['title']}: {len(profile['discs'])} on the list, {played} played"
              + (f", vector programs: not said for {', '.join(open_ones)}" if open_ones else ""))
    print(f"{len(paths)} profiles, {failed} with errors")
    return 1 if failed or not paths else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
