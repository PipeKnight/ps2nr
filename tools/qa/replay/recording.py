"""Offline evidence from the ps2-inputs 1 writer in runtime/src/quick_keys.inc."""
from dataclasses import dataclass
from itertools import combinations
import re

from ..common import number, require


@dataclass
class Recording:
    settings: dict
    pads: dict
    checks: dict
    end: int


FIELDS = ("buttons", "axis0", "axis1", "axis2", "axis3", "l2", "r2", "connected", "cross", "square")


def read_recording(lines):
    lines = iter(lines)
    require(next(lines, "").strip() == "ps2-inputs 1", "unsupported recording")
    settings, pads, checks = {}, {}, {}
    end = last = None
    for line in lines:
        parts = line.split()
        if not parts:
            continue
        require(end is None, "data after end")
        tag, *args = parts
        if tag == "e":
            require(len(args) == 1, "invalid end")
            end = number(args[0])
        elif tag in ("p1", "p2", "p3", "p4", "h"):
            require(args, "missing frame")
            frame = number(args[0])
            require(last is None or frame >= last, "out of order")
            last = frame
            if tag == "h":
                require(len(args) == 2 and re.fullmatch("[0-9a-fA-F]{8}", args[1])
                        and frame not in checks, "invalid checkpoint")
                checks[frame] = int(args[1], 16)
                continue
            key = frame, tag
            require(key not in pads and frame not in checks, "duplicate or late pad")
            require(len(args) in (9, 11) and re.fullmatch("[0-9a-fA-F]{4}", args[1]), "invalid pad")
            require(args[8] in ("0", "1"), "invalid connection")
            values = tuple(number(x, 255) for x in args[2:])
            pads[key] = (int(args[1], 16), *values) + ((255, 255) if len(args) == 9 else ())
        else:
            require(last is None and tag not in settings and args, "invalid header")
            if tag in ("program", "disc", "game-dir", "recorded"):
                continue
            if tag == "start":
                require((len(args) == 3 and args[0] == "power-on" and args[-1] == "0")
                        or (len(args) >= 4 and args[0] == "state"), "invalid start")
                require(args[-2] == "frame", "invalid start")
                # Filenames carry no identity. Match state contents separately.
                settings[tag] = (args[0], number(args[-1]))
            elif tag == "check-every":
                require(len(args) == 3 and args[:2] == ["15", "slices"], "unsupported cadence")
                slices = number(args[2], 4096)
                require(slices and not slices & (slices - 1), "invalid slice count")
                settings[tag] = slices
            elif tag == "rtc":
                require(len(args) == 1, "invalid clock")
                settings[tag] = number(args[0])
            elif tag == "pace":
                pace = " ".join(args)
                require(re.fullmatch(r"(?:[1-8](?: copy)?|1(?: copy)? once)", pace), "invalid pace")
                settings[tag] = pace
            else:
                options = {"pal": ("0", "1"), "disc-program": ("1",), "card": ("none", "state", "file")}
                require(tag in options and len(args) == 1 and args[0] in options[tag], "invalid setting")
                settings[tag] = args[0]
    require({"start", "pal", "check-every"} <= settings.keys(), "missing header")
    settings.setdefault("pace", "1")
    start = settings["start"][1]
    require(end is not None and pads and checks and last <= end, "incomplete recording")
    ports = {port for frame, port in pads if frame == start + 1}
    require(ports in ({"p1", "p2"}, {"p1", "p2", "p3", "p4"})
            and all(frame > start and port in ports for frame, port in pads), "incomplete initial pads")
    require(len(checks) == end // 15 - start // 15 and
            all(f == (start // 15 + i) * 15 for i, f in enumerate(checks, 1)), "checkpoint coverage")
    return Recording(settings, pads, checks, end)


def compare(a, b):
    changed = sorted(k for k in a.settings.keys() | b.settings.keys() if a.settings.get(k) != b.settings.get(k))
    pad = None
    for key in sorted(a.pads.keys() | b.pads.keys()):
        x, y = a.pads.get(key), b.pads.get(key)
        if x != y:
            fields = ["sample"] if x is None or y is None else [f for f, u, v in zip(FIELDS, x, y) if u != v]
            pad = dict(frame=key[0], port=key[1], fields=fields)
            break
    checkpoint = next((f for f in sorted(a.checks.keys() | b.checks.keys())
                       if a.checks.get(f) != b.checks.get(f)), None)
    status = "inconclusive" if changed or pad or a.end != b.end else "different" if checkpoint else "match"
    return dict(status=status, settings_differ=changed, first_pad=pad, first_checkpoint=checkpoint,
                end_frames=[a.end, b.end], checkpoint_counts=[len(a.checks), len(b.checks)])


def check_card(initial, reference, candidate):
    """A short run on a disposable card can have at most one first-write backup."""
    directory = candidate.with_suffix(".backups")
    backups = list(directory.glob("*.ps2")) if directory.exists() else []
    require(len(backups) <= 1, "multiple backups")
    cards = [initial, reference, candidate, *backups]
    require(all(p.is_file() and p.stat().st_size for p in cards), "missing or empty card")
    require(not any(a.samefile(b) for a, b in combinations(cards, 2)), "card files must be independent")
    before, expected, actual = (p.read_bytes() for p in cards[:3])
    require(bool(backups) == (before != actual), "unexpected backup count")
    if backups:
        require(backups[0].read_bytes() == before, "incorrect first-write backup")
    return dict(status="match" if actual == expected else "different", updated=before != actual)
