"""The capability report: every feature of scripts/features.toml as working, unavailable (why) or in need of a game adapter (for what).

    python scripts/capabilities.py [--source EXPORTED_SDK] [--profile GAME.toml]     prints the report
    python scripts/capabilities.py --markdown                                         the table of docs/new-game.md

The export writes it into host/capabilities.hpp, and ps2run --capabilities prints it. The answer comes from the source itself.
"Working" means that the code is there; the last column names the test that proves it, or says that there is none.
"""
import argparse
from pathlib import Path
import re
import sys
import tomllib

from game_profile import GENRES, ProfileError, fields, load

ROOT = Path(__file__).resolve().parents[1]
KNOWN = {"id": str, "name": str, "found": list, "test": str, "untested": str, "with": str, "missing": str, "adapter": str, "genre": str}


def features(text):
    """The checked list"""
    raw = tomllib.loads(text)
    if set(raw) != {"feature"}:
        raise ProfileError(f"features.toml: only [[feature]] tables, not {', '.join(sorted(set(raw) - {'feature'})) or 'nothing'}")
    seen = set()
    for f in raw["feature"]:
        where = f"features.toml, {f.get('id', f.get('name', 'a feature without an id'))}"
        fields(where, f, KNOWN)
        if not re.fullmatch(r"[a-z]+(\.[a-z0-9]+(-[a-z0-9]+)*)", f.get("id", "")) or f["id"] in seen:
            raise ProfileError(f"{where}: needs an id of its own, such as display.look")
        seen.add(f["id"])
        for key, value in f.items():
            if key != "found" and (not value.strip() or re.search(r'[\t\n"\\]', value)):
                raise ProfileError(f"{where}: {key} is empty or holds a character the report cannot carry")
        if "name" not in f or f.get("genre", "racing") not in GENRES:
            raise ProfileError(f"{where}: needs a name, and a genre only if it is a known one")
        if "missing" in f and "adapter" in f:
            raise ProfileError(f"{where}: missing or adapter, not both")
        if "found" in f:
            if len(f["found"]) != 2 or not all(isinstance(x, str) and x for x in f["found"]):
                raise ProfileError(f"{where}: found = [file, text]")
            if ("test" in f) == ("untested" in f):
                raise ProfileError(f"{where}: either a test or the reason why there is none")
        elif "test" in f or "untested" in f:
            raise ProfileError(f"{where}: a test needs a place where the feature is found")
        elif "missing" not in f and "adapter" not in f:
            raise ProfileError(f"{where}: says neither where it is found nor why it is missing")
    return raw["feature"]


def report(source, known, genre):
    """[(id, status, detail, proof)] for the source tree of one game"""
    lines = []
    tests = (Path(source) / "tests/suite.txt").read_text(encoding="utf-8").split()
    for f in known:
        if "test" in f and f["test"] not in tests:
            raise ProfileError(f"{f['id']}: its test {f['test']} is not in tests/suite.txt")
        if "genre" in f and f["genre"] != genre:
            continue
        path = Path(source) / f["found"][0] if "found" in f else None
        if path and path.is_file() and f["found"][1] in path.read_text(encoding="utf-8", errors="replace"):
            lines.append((f["id"], "working", "with " + f["with"] if "with" in f else "", f.get("test") or "no test: " + f["untested"]))
        elif "adapter" in f:
            lines.append((f["id"], "needs a game adapter", f["adapter"], ""))
        elif "missing" in f:
            lines.append((f["id"], "unavailable", f["missing"], ""))
        else:
            raise ProfileError(f"{f['id']}: {f['found'][1]!r} is not in {f['found'][0]}. If the feature was moved, features.toml has to follow.")
    return lines


def text(lines, known, title, discs):
    names = {f["id"]: f["name"] for f in known}
    count = {s: sum(l[1] == s for l in lines) for s in ("working", "unavailable", "needs a game adapter")}
    proved = sum(l[1] == "working" and not l[3].startswith("no test") for l in lines)
    out = [f"game\t{title}"]
    out += [f"disc\t{d['serial']}\t{', '.join([d['boot'], *d['also']])}\t{'played: ' + ', '.join(d['tested']) if d['tested'] else 'recognised, not played'}" for d in discs]
    out += ["\t".join(("feature", l[0], l[1], names[l[0]], l[2], l[3])) for l in lines]
    out.append(f"sum\t{count['working']} working, {proved} of them with a test\t{count['unavailable']} unavailable\t{count['needs a game adapter']} need a game adapter")
    return "\n".join(out) + "\n"


def header(body):
    """The report as a C++ header, one string literal for each line"""
    lines = " \\\n".join('    "' + line.replace("\\", "\\\\").replace('"', '\\"').replace("\t", "\\t") + '\\n"' for line in body.splitlines())
    return ("#pragma once\n\n// Made by the export (scripts/capabilities.py) from the source of this SDK. ps2run --capabilities prints it.\n"
            f"#define PS2_CAPABILITIES \\\n{lines}\n")


def markdown(known, lines):
    status = {l[0]: l for l in lines}
    out = ["| Feature | Without a profile | Proof |", "|---|---|---|"]
    for f in known:
        _, state, detail, proof = status[f["id"]]
        shown = {"working": "Working", "unavailable": "Unavailable", "needs a game adapter": "Needs a game adapter"}[state]
        proof = proof if proof.startswith("no test") else f"`{proof}`" if proof else ""
        out.append(f"| {f['name']}{' (racing games)' if 'genre' in f else ''} | {shown}{': ' + detail if detail else ''} | {proof} |")
    return "\n".join(out) + "\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--source", type=Path, default=ROOT)
    ap.add_argument("--profile", type=Path)
    ap.add_argument("--title", help="for a game without a profile")
    ap.add_argument("--markdown", action="store_true")
    ap.add_argument("--header", action="store_true", help="as the C++ header of an SDK")
    o = ap.parse_args()
    try:
        known = features((ROOT / "scripts/features.toml").read_text(encoding="utf-8"))
        profile = load(o.profile) if o.profile else {"title": o.title or "any racing game", "genre": "" if o.title else "racing", "discs": []}
        lines = report(o.source, known, profile["genre"])
    except ProfileError as error:
        sys.exit(str(error))
    body = text(lines, known, profile["title"], profile["discs"])
    sys.stdout.reconfigure(encoding="utf-8", newline="\n")
    sys.stdout.write(markdown(known, lines) if o.markdown else header(body) if o.header else body)


if __name__ == "__main__":
    main()
