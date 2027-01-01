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
"""
from pathlib import Path
import re
import sys
import tomllib

ROOT = Path(__file__).resolve().parents[1]
GENRES = {"racing"}
FIELDS = {"schema": int, "game": str, "title": str, "genre": str, "achievements": dict, "disc": list}
ACHIEVEMENTS = {"id": int, "names": list}
DISC = {"serial": str, "boot": str, "also": list, "vectors": str, "tested": list}
VECTORS = ("boot", "drive", "own", "none")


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
    return {"game": game, "title": raw["title"], "genre": genre, "achievement_id": mine.get("id", 0), "achievement_names": names, "discs": discs}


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
