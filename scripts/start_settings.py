"""The list of settings for the start window of a game (scripts/StartWindow.cs): those of scripts/start_settings.toml that its source has.

    python scripts/start_settings.py [--source EXPORTED_SDK] [--out FILE]

The package of a game runs this on the SDK it was built with and puts the list into its program. So the window never offers what the game does not
have. One line for each thing, its parts apart by a tab:
    setting <line of keys.ini> <label>, then for it: default <value> or unset <words>, older <line> <word> <value>, choice <value> <words>
"""
import argparse
from pathlib import Path
import re
import sys
import tomllib

ROOT = Path(__file__).resolve().parents[1]


class ListError(ValueError):
    pass


def settings(text):
    """The checked list"""
    raw = tomllib.loads(text)["setting"]
    for s in raw:
        where = f"start_settings.toml, {s.get('line', 'a setting without a line')}"
        if not re.fullmatch(r"[a-z][a-z0-9_]*", s.get("line", "")) or not {"label", "found", "choices"} <= set(s) <= {"line", "label", "found", "default", "unset", "older", "choices"}:
            raise ListError(f"{where}: needs line, label, found and choices, and knows default, unset and older")
        values = [c[0] for c in s["choices"]]
        if ("default" in s) == ("unset" in s) or s.get("default", values[0]) not in values or len(set(values)) != len(values) or len(values) < 2:
            raise ListError(f"{where}: two or more values, and either one of them as default or the words for none")
        if "older" in s and (len(s["older"]) != 3 or s["older"][2] not in values):
            raise ListError(f"{where}: older = [line, word, one of the values]")
        words = [s["label"], s.get("unset", "x"), *s.get("older", []), *(part for c in s["choices"] for part in c[:2])]
        if any(not w.strip() or re.search(r"[\t\r\n]", w) or not w.isascii() for w in words):
            raise ListError(f"{where}: a word is empty or holds a character the list cannot carry")
    if len({s["line"] for s in raw}) != len(raw):
        raise ListError("start_settings.toml: a line stands there twice")
    return raw


def has(source, found):
    file, text = found
    path = Path(source, file)
    return path.is_file() and text in path.read_text(encoding="utf-8")


def rows(source, known):
    """The list for the game whose engine is in source"""
    out = []
    for s in known:
        choices = [c for c in s["choices"] if len(c) < 3 or has(source, c[2])]
        if not has(source, s["found"]) or len(choices) < 2:
            continue
        out.append(("setting", s["line"], s["label"]))
        out.append(("default", s["default"]) if "default" in s else ("unset", s["unset"]))
        if "older" in s:
            out.append(("older", *s["older"]))
        out += [("choice", *c[:2]) for c in choices]
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--source", type=Path, default=ROOT)
    ap.add_argument("--out", type=Path)
    o = ap.parse_args()
    try:
        known = settings((Path(__file__).parent / "start_settings.toml").read_text(encoding="utf-8"))
    except ListError as e:
        sys.exit(str(e))
    text = "".join("\t".join(row) + "\n" for row in rows(o.source, known))
    if o.out:
        o.out.write_bytes(text.encode())
    else:
        sys.stdout.write(text)


if __name__ == "__main__":
    main()
