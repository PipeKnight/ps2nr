"""Offline checks for ps2nr. Only allowlisted fields appear in the JSON output."""
import argparse
import json
from pathlib import Path

from .common import Invalid, require
from .performance.frames import benchmark, check_cache, read_frames
from .replay.recording import check_card, compare, read_recording


def read(path, reader):
    with path.open(encoding="utf-8-sig") as src:
        return reader(src)


def run(args):
    if args.command == "check-determinism":
        require(not args.control.samefile(args.candidate), "need independent recordings")
        return compare(read(args.control, read_recording), read(args.candidate, read_recording))
    if args.command == "check-card":
        return check_card(args.initial, args.reference, args.candidate)
    rows = read(args.frames, read_frames)
    if args.command == "benchmark":
        return benchmark(rows, args.first, args.last, args.window)
    with args.log.open(encoding="utf-8-sig", errors="replace") as log:
        return check_cache(rows, log, args.max_interpreted)


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    commands = cli.add_subparsers(dest="command", required=True)
    replay = commands.add_parser("check-determinism", help="compare two completed .inputs timelines")
    replay.add_argument("control", type=Path)
    replay.add_argument("candidate", type=Path)
    card = commands.add_parser("check-card", help="compare disposable cards and verify the first backup")
    for name in ("initial", "reference", "candidate"):
        card.add_argument(name, type=Path)
    measure = commands.add_parser("benchmark", help="summarize an inclusive PS2_FRAME_LOG range")
    measure.add_argument("frames", type=Path)
    measure.add_argument("first", type=int)
    measure.add_argument("last", type=int)
    measure.add_argument("--window", type=int, default=60)
    cache = commands.add_parser("check-cache", help="require warm VU1 coverage")
    cache.add_argument("frames", type=Path)
    cache.add_argument("log", type=Path)
    cache.add_argument("--max-interpreted", type=int, default=0)
    try:
        report = run(cli.parse_args(argv))
    except Invalid as exc:
        report = dict(status="inconclusive", reason=str(exc))
    except (OSError, UnicodeError):
        report = dict(status="inconclusive", reason="unreadable evidence")
    print(json.dumps(report, sort_keys=True))
    return {"match": 0, "measured": 0, "different": 1, "inconclusive": 2}[report["status"]]


if __name__ == "__main__":
    raise SystemExit(main())
