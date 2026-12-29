"""Versioned evidence for fixed-scale window replays. No raw log text in reports."""
from dataclasses import dataclass
from hashlib import sha256
from io import StringIO
import json
from pathlib import Path
import re
import shlex
from statistics import median, variance

from ..common import Invalid, number, require
from ..replay.recording import Recording, compare, read_recording
from .frames import benchmark, check_cache, read_frames


VERSION = 1
MANIFEST = "qa-run.json"
FILES = ("exe", "sdk", "profile", "disc", "settings")
LABELS = ("edition", "machine", "power", "driver")
PHASES = ("startup", "menu", "driving", "gameplay")
CHANGES = {"repeat": (), "build": ("exe", "sdk", "profile"),
           "scale": ("scale",), "presentation": ("presentation", "surface")}
# Unknown switches may enable tracing or affect the submission path. Keep
# such observations local until their effect has been reviewed.
TIMING_OPTIONS = set("""
PS2_AUTO_SCALE PS2_AVX2 PS2_GPU_BACKEND PS2_GPU_SUBMIT_THREAD PS2_GS PS2_GS_PCSX2
PS2_NO_LIMIT PS2_PACE PS2_FRAME_TIMER PS2_AUDIO_STRETCH PS2_AUDIO_STRETCH_MAX
PS2_AUDIO_WAIT_VIDEO PS2_ONE_THREAD PS2_NO_VU_THREAD PS2_NO_WATCHDOG PS2_MULTITAP
PS2_KEYS PS2_VU_LIVE PS2_EE_LIVE PS2_EE_LIVE_BG PS2_EE_LIVE_QUICK PS2_NO_LOG_COPY
PS2_IOP_LIVE PS2_PRESENT_MODE PS2_FRAME_LATENCY
""".split())


def digest_file(path):
    require(path.is_file() and path.stat().st_size, "missing or empty source")
    digest = sha256()
    with path.open("rb") as src:
        for chunk in iter(lambda: src.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def fingerprint(value):
    return sha256(json.dumps(value, sort_keys=True).encode()).hexdigest()


def input_id(data):
    # Match the runtime's live::fnv tag on the exact bytes read by replay_begin.
    h = 0xcbf29ce484222325
    for byte in data:
        h = ((h ^ byte) * 0x100000001b3) & 0xffffffffffffffff
    return f"{h:016x}"


def validate_conditions(c):
    hashes = (*FILES, *LABELS)
    numbers = ("first", "last", "refresh_millihz", "seed", "state_version")
    require(type(c) is dict and c.keys() == set((*hashes, *numbers, "state", "card", "phase", "cache")),
            "incomplete run conditions")
    for key in (*hashes, "state", "card"):
        if key in ("state", "card") and c[key] is None:
            continue
        require(type(c[key]) is str and re.fullmatch("[0-9a-f]{64}", c[key]), "invalid digest")
    require(all(type(c[k]) is int and 0 <= c[k] < 2**64 for k in numbers), "invalid run number")
    require(c["phase"] in PHASES and c["cache"] in ("cold", "warm"), "invalid phase or cache")
    require(c["refresh_millihz"] and c["first"] <= c["last"], "invalid refresh or range")
    require(4 <= c["state_version"] <= 13 if c["state"] else c["state_version"] == 0, "invalid state version")


def conditions(args):
    c = {key: digest_file(getattr(args, key)) for key in FILES}
    for key in LABELS:
        value = getattr(args, key).strip()
        require(value and value.lower() not in ("unknown", "n/a", "none"), "missing experiment identity")
        c[key] = fingerprint(value)
    for key in ("phase", "cache", "first", "last", "refresh_millihz", "seed"):
        c[key] = getattr(args, key)
    c.update(state=None, state_version=0, card=None)
    if args.state:
        with args.state.open("rb") as src:
            header = src.read(12)
        require(len(header) == 12 and header[:8] == b"PS2STATE", "invalid state header")
        c.update(state_version=int.from_bytes(header[8:], "little"), state=digest_file(args.state))
    if args.card:
        c["card"] = digest_file(args.card)
    validate_conditions(c)
    return c


def one(log, pattern, reason):
    hits = re.findall("^" + pattern + "$", log, re.M)
    require(len(hits) == 1, reason)
    return hits[0]


def tokens(text):
    require("..." not in text, "truncated launch metadata")
    try:
        return shlex.split(text)
    except ValueError:
        raise Invalid("invalid launch metadata") from None


def launch(log, run, scale, route, settings, submit, backend, threads, vu):
    command = tokens(one(log, r"\[run\] started with: (.+)", "missing or repeated command"))
    require(len(command) >= 3 and command.count("--replay") == 1 and "--replay-continue" not in command,
            "expected one strict replay")
    require(command[command.index("--replay") + 1:][:1] == ["run.inputs"], "unexpected recording name")
    require(command.count("--load-state") == (settings["start"][0] == "state")
            and command.count("--memcard") == (settings["card"] != "none"), "launch inputs disagree")
    raw = one(log, r"\[env\] PS2_ variables set: (.+)", "missing or repeated environment")
    options = {}
    for token in tokens(raw):
        key, sep, value = token.partition("=")
        require(sep and re.fullmatch("PS2_[A-Z0-9_]+", key) and key not in options, "ambiguous environment")
        options[key] = value
    require(options.pop("PS2_QA_RUN", None) == str(run) and options.pop("PS2_FRAME_LOG", None) == "frames.csv",
            "run or frame destination mismatch")
    require(options.pop("PS2_SCALE", None) == str(scale) and options.get("PS2_AUTO_SCALE", "0") == "0",
            "requested scale did not take effect")
    require(options.pop("PS2_SDL_RENDERER", None) == ("1" if route == "SDL" else None),
            "presentation request did not take effect")
    capture = any("CAPTURE" in k or "DUMP" in k or k == "PS2_AUDIO_HEARD" for k in options) or any(
        k in command for k in ("--frames-dir", "--frame-at", "--frame-every", "--save-state", "--record"))
    trace = options.keys() - TIMING_OPTIONS or any(k.startswith("--trace") or k == "--misses" for k in command)
    if not capture and not trace:
        require(options.get("PS2_GPU_SUBMIT_THREAD", submit) == submit, "GPU submission request did not take effect")
        if "PS2_GPU_BACKEND" in options:
            names = {"vulkan": "Vulkan", "dx12": "Direct3D 12", "d3d12": "Direct3D 12",
                     "gl": "OpenGL"}
            require(names.get(options["PS2_GPU_BACKEND"].lower()) == backend, "requested GPU backend unavailable")
        require("PS2_ONE_THREAD" not in options or threads == "0", "single-thread request did not take effect")
        require("PS2_NO_VU_THREAD" not in options or vu == "0", "VU thread request did not take effect")
    return dict(command=fingerprint(command[1:]), options=fingerprint(options),
                instrumentation="capture" if capture else "trace" if trace else "timing")


@dataclass
class Run:
    directory: Path
    manifest: dict
    recording: Recording
    rows: list

    @property
    def id(self):
        return self.manifest["run"]


def observe(directory, c):
    data = {n: (directory / n).read_bytes() for n in ("run.inputs", "frames.csv", "runner.log")}
    log = data["runner.log"].decode("utf-8-sig", errors="replace").replace("\r\n", "\n")
    rec = read_recording(StringIO(data["run.inputs"].decode("utf-8")))
    s = rec.settings
    kind, start = s["start"]
    require(s.get("rtc") and "card" in s, "incomplete recording identity")
    require((kind == "state") == bool(c["state"]) and (s["card"] != "none") == bool(c["card"]),
            "starting state or card missing or unexpected")
    require(re.findall(r"^\[state\] loaded frame (\d+)$", log, re.M) == ([str(start)] if c["state"] else []),
            "unexpected state load")
    expected = (str(start), str(rec.end), str(len(rec.checks)))
    require(one(log, r"\[replay\] .+: frames (\d+) to (\d+), (\d+) checkpoints",
                "missing or repeated replay start") == expected, "replay start mismatch")
    require("[replay] DIFFERENT:" not in log and
            one(log, r"\[replay\] same to the end: frames (\d+) to (\d+), (\d+) checkpoints all equal",
                "unconfirmed replay") == expected, "replay divergence or missing checkpoint")
    end, cycles = one(log, r"\[ee\] stopped after (\d+) frames, (\d+) cycles: the replay is over",
                      "incomplete replay stop")
    require(number(end) == rec.end and number(cycles), "invalid guest stop")
    tag, rtc, pal, ports = one(log, r"\[qa\] replay=([0-9a-f]{16}) rtc=(\d+) pal=([01]) ports=([24])",
                               "missing or repeated replay identity")
    require(tag == input_id(data["run.inputs"]) and number(rtc) == s["rtc"] and pal == s["pal"]
            and number(ports) == len({p for _, p in rec.pads}), "recording differs from playback")
    run, w, h, hz, threads, vu, audio, pace, auto, hitch = one(
        log, r"\[qa\] v1 run=(\d+) size=(\d+)x(\d+) hz=(\d+) threads=([01]) vu=([01]) "
             r"audio=([01]) pace=(clock|audio|free) auto=([01]) hitch=([01])", "missing or repeated host evidence")
    require(number(run) and number(w) and number(h) and auto == "0", "invalid window or automatic scaling")
    require("[qa] display changed" not in log and "[qa] focus lost" not in log, "display or focus changed")
    require(not number(hz) or abs(number(hz) * 1000 - c["refresh_millihz"]) < 1000, "refresh mismatch")
    require(threads == "1" or vu == "0", "inconsistent thread mode")
    rows = read_frames(StringIO(data["frames.csv"].decode("utf-8-sig")), number(run))
    require(rows[0]["frame"] == start + 2 and rows[-1]["frame"] == rec.end, "incomplete frame coverage")
    require(start + 2 <= c["first"] <= c["last"] <= max(rec.checks), "unverified measurement interval")
    require(all(r["wall_ms"] > 0 for r in rows), "zero frame interval")
    adapter, backend = one(log, r"\[gpu\] (.+ \([^\n]*\)) on (Vulkan|Direct3D 12|Metal|OpenGL|OpenGL ES)",
                           "missing or repeated adapter")
    route = one(log, r"\[window\] presenting through (WebGPU|SDL)", "missing or mixed presentation")
    surface = None
    if route == "WebGPU":
        surface = one(log, r"\[gpu\] presenting with (Immediate|Mailbox|Fifo|FifoRelaxed) "
                           r"\(the surface offers .+\), frame latency (default|[1-8])", "missing or mixed surface mode")
    else:
        require("[gpu] presenting with " not in log, "unexpected WebGPU surface")
    submit, scale = one(log, r"\[qa\] gpu submit=([012]) scale=([123468])", "missing or mixed GPU submission")
    displays = one(log, r"\[gpu\] [1-9]\d* submits, dispatches: .+\bdisplay ([1-9]\d*)\b.*", "missing GPU display activity")
    require("resolution scale switched" not in log and not re.search(r"^\[menu\] (?!the quick menu: F1)", log, re.M),
            "settings changed during playback")
    facts = launch(log, run, scale, route, s, submit, backend, threads, vu)
    require(hitch == "0" or facts["instrumentation"] != "timing", "unreported instrumentation")
    require("[audio] the sound device is gone" not in log and "[audio] the sound now plays" not in log,
            "audio device changed")
    device = stretch = None
    require(audio == "1" or pace != "audio", "audio pacing without a device")
    if audio == "1":
        device = fingerprint(one(log, r"\[audio\] sound device (.+?)(?:, from .+)?; the game's sound is 48000 Hz stereo",
                                 "missing or repeated audio device"))
        stretch = one(log, r"\[audio\] (when the game runs slower|stretching is off:).+", "missing audio mode")
        one(log, r"\[audio\] the device got \d+\.\d+ s of sound in \d+\.\d+ s; the queue ran dry \d+ times "
                 r"\(about \d+\.\d+ s of silence in between\), \d+ samples dropped", "invalid audio summary")
    else:
        require("[audio] the device got " not in log, "inconsistent sound device")
    facts.update(guest_cycles=number(cycles), adapter=fingerprint(adapter), backend=backend,
                 presentation=route, surface=surface, scale=number(scale), submit=number(submit), threads=number(threads),
                 vu_thread=number(vu), size=[number(w), number(h)], display_hz=number(hz), audio=device, pace=pace,
                 stretch=None if stretch is None else stretch.startswith("when"),
                 rtc=number(rtc), pal=number(pal), ports=number(ports), input_range=[start + 1, rec.end],
                 checkpoints=len(rec.checks), display_dispatches=number(displays), columns=list(rows[0]))
    if c["cache"] == "warm":
        require(not re.search(r"^\[ee-live[^]]*\].*(?:switched in|, compile |translating it in the background|"
                              r"making (?:it|them) again|translating failed|[1-9]\d* windows translated in the background)", log, re.M),
                "EE compilation during warm run")
        require(not re.search(r"^\[iop-live[^]]*\] (?:compiled |stopping IOP live compilation)", log, re.M),
                "IOP compilation during warm run")
        cache = check_cache(rows, log.splitlines(), 0)
        require(cache["status"] == "match", "unverified warm cache or unexpected compilation")
        facts.update(loaded=cache["loaded"], vif_started=cache["vif_started"])
    hashes = {k: sha256(v).hexdigest() for k, v in data.items()}
    hashes["conditions"] = fingerprint(c)
    return Run(directory, dict(version=VERSION, run=number(run), conditions=c, observed=facts, sha256=hashes), rec, rows)


def create(args):
    run = observe(args.directory, conditions(args))
    path = args.directory / MANIFEST
    require(not path.exists(), "manifest already exists")
    with path.open("x", encoding="utf-8") as out:
        json.dump(run.manifest, out, sort_keys=True, indent=2)
        out.write("\n")
    return dict(status="recorded", version=VERSION, run=run.id, fields=[args.first, args.last])


def unique_keys(items):
    require(len(dict(items)) == len(items), "duplicate manifest field")
    return dict(items)


def load(directory):
    try:
        doc = json.loads((directory / MANIFEST).read_text(encoding="utf-8"), object_pairs_hook=unique_keys)
    except (ValueError, RecursionError):
        raise Invalid("invalid manifest JSON") from None
    require(type(doc) is dict and type(doc.get("version")) is int and doc["version"] == VERSION,
            "unsupported manifest version")
    validate_conditions(doc.get("conditions"))
    run = observe(directory, doc["conditions"])
    require(fingerprint(doc) == fingerprint(run.manifest), "manifest or capture changed")
    return run


def compatible(left, right, change):
    timeline = compare(left.recording, right.recording)
    if pad := timeline["first_pad"]:
        raise Invalid(f"controller input differs at frame {pad['frame']} on {pad['port']}")
    if timeline["first_checkpoint"] is not None:
        raise Invalid(f"guest checkpoints differ at frame {timeline['first_checkpoint']}")
    require(timeline["status"] == "match", "recording settings or length differ")
    a = left.manifest["conditions"] | left.manifest["observed"]
    b = right.manifest["conditions"] | right.manifest["observed"]
    changed = {key for key in a.keys() | b.keys() if a.get(key) != b.get(key)}
    unexpected = changed.difference(CHANGES[change])
    # Keys come exclusively from the validated schema. Never expose their values.
    require(not unexpected, "mismatched conditions: " + ", ".join(sorted(unexpected)))
    if change != "repeat":
        require(("exe" if change == "build" else change) in changed, "requested change absent")


def compare_runs(args):
    require(len(args.control) == len(args.candidate) >= 3, "need at least three matched pairs")
    groups = [[load(d) for d in dirs] for dirs in (args.control, args.candidate)]
    seen = set()
    for runs in groups:
        for run in runs:
            for name in ("runner.log", "frames.csv"):
                st = (run.directory / name).stat()
                identity = (st.st_dev, st.st_ino)
                require(identity not in seen, "reused run evidence")
                seen.add(identity)
            facts = run.manifest["observed"]
            require(facts["instrumentation"] == "timing" and run.manifest["conditions"]["cache"] == "warm",
                    "timing requires uninstrumented warm runs")
            require(facts["display_hz"], "unverified display refresh")
            compatible(runs[0], run, "repeat")
    compatible(groups[0][0], groups[1][0], args.change)
    ordered = sorted((r.id, side) for side, runs in enumerate(groups) for r in runs)
    require(len({i for i, _ in ordered}) == len(ordered), "duplicate run ID")
    sides = [side for _, side in ordered]
    require(all(sides[i] != sides[i + 1] and (i == 0 or sides[i] != sides[i - 2])
                for i in range(0, len(sides), 2)), "alternate pair order (AB BA AB)")
    c = groups[0][0].manifest["conditions"]
    fields = c["first"], c["last"]
    summaries = []
    for runs in groups:
        results = [benchmark(r.rows, *fields, args.window) for r in sorted(runs, key=lambda x: x.id)]
        summaries.append({key: [row[key] for row in results]
                          for key in ("median_ms", "p95_ms", "p99_ms", "worst_mean_ms")})
    metrics = {}
    for key, a in summaries[0].items():
        b = summaries[1][key]
        deltas = [y - x for x, y in zip(a, b)]
        metrics[key] = dict(control=median(a), candidate=median(b), paired_delta=median(deltas),
                            control_variance=variance(a), candidate_variance=variance(b), delta_variance=variance(deltas))
    return dict(status="measured", change=args.change, phase=c["phase"], fields=fields,
                pairs=len(args.control), window=args.window, metrics=metrics)
