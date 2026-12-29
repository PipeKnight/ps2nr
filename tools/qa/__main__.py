"""Offline checks for ps2nr. Only allowlisted fields appear in the JSON output."""
import argparse
import json
from pathlib import Path

from .common import Invalid, require
from .performance.frames import benchmark, check_cache, read_frames
from .performance import runs
from .replay.recording import check_card, compare, read_recording


def read(path, reader):
    with path.open(encoding="utf-8-sig") as src:
        return reader(src)


def run(args):
    if args.command == "manifest":
        return runs.create(args)
    if args.command == "compare":
        return runs.compare_runs(args)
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
    manifest = commands.add_parser("manifest", help="verify a window replay and write private qa-run.json")
    manifest.add_argument("directory", type=Path, help="contains run.inputs, frames.csv and runner.log")
    for name in runs.FILES:
        manifest.add_argument("--" + name, type=Path, required=True)
    for name in runs.LABELS:
        manifest.add_argument("--" + name, required=True)
    for name in ("first", "last", "refresh-millihz", "seed"):
        manifest.add_argument("--" + name, type=int, required=True)
    manifest.add_argument("--state", type=Path, help="initial state")
    manifest.add_argument("--card", type=Path, help="unmodified initial card")
    manifest.add_argument("--phase", choices=runs.PHASES, required=True)
    manifest.add_argument("--cache", choices=("cold", "warm"), required=True)
    paired = commands.add_parser("compare", help="compare at least three alternating pairs of warm replays")
    paired.add_argument("--control", type=Path, nargs="+", required=True)
    paired.add_argument("--candidate", type=Path, nargs="+", required=True)
    paired.add_argument("--change", choices=tuple(runs.CHANGES), required=True)
    paired.add_argument("--window", type=int, default=60)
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
    return {"match": 0, "measured": 0, "recorded": 0, "different": 1, "inconclusive": 2}[report["status"]]


if __name__ == "__main__":
    raise SystemExit(main())
