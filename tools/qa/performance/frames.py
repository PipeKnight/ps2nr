"""Field timings and warm-cache evidence. Wall time alone cannot identify GPU work."""
from math import ceil
import re
from statistics import median, mean

from ..common import number, require


HEADER = "frame wall_ms cpu_ms wait_window_ms wait_sound_ms shapes interpreted audio_ms".split()


def read_frames(lines, run=None):
    lines = iter(lines)
    header = next(lines, "").split()
    if header[:3] == ["#", "ps2nr-qa", "1"]:
        require(len(header) == 4 and number(header[3]) > 0, "invalid frame run ID")
        require(run is None or number(header[3]) == run, "frame run ID mismatch")
        header = next(lines, "").split()
    else:
        require(run is None, "missing frame run ID")
    require(header in (HEADER, HEADER + ["card_ms"]), "unsupported frame header")
    rows = []
    for line in lines:
        values = line.split()
        require(len(values) == len(header), "incomplete frame row")
        row = {}
        for key, text in zip(header, values):
            if key.endswith("_ms"):
                require(re.fullmatch(r"[0-9]{1,20}(?:\.[0-9]+)?", text), "invalid milliseconds")
                row[key] = float(text)
            else:
                row[key] = number(text)
        require(not rows or rows[-1]["frame"] + 1 == row["frame"], "nonconsecutive frames")
        rows.append(row)
    require(rows, "missing frame rows")
    return rows


def benchmark(rows, first, last, window):
    require(rows[0]["frame"] <= first <= last <= rows[-1]["frame"], "missing requested frames")
    offset = rows[0]["frame"]
    sample = rows[first - offset:last - offset + 1]
    require(1 <= window <= len(sample), "insufficient window")
    times = [r["wall_ms"] for r in sample]
    ordered = sorted(times)
    # Integer hundredths match FrameLog's %.2f and keep the first tied window.
    ticks = [round(t * 100) for t in times]
    peak = rolling = sum(ticks[:window])
    start = first
    for i in range(window, len(sample)):
        rolling += ticks[i] - ticks[i - window]
        if rolling > peak:
            peak, start = rolling, first + i - window + 1
    return dict(status="measured", fields=[first, last], median_ms=median(times),
                p95_ms=ordered[ceil(len(times) * .95) - 1], p99_ms=ordered[ceil(len(times) * .99) - 1],
                worst_window=[start, start + window - 1], worst_mean_ms=peak / (100 * window),
                mean_ms={k: mean(r[k] for r in sample) for k in sample[0] if k.endswith("_ms")},
                device="untested")


def check_cache(rows, lines, budget):
    require(budget >= 0, "negative interpreter budget")
    loaded = started = None
    built = 0
    for line in lines:
        if line.startswith("[vu-live "):
            if "compiled vector programs" in line or "] loaded " in line:
                match = re.match(r"\[vu-live \+[0-9]+\.[0-9]s\] loaded ([0-9]+) compiled vector programs from [1-9][0-9]* files in .+", line)
                require(match and loaded is None, "invalid or repeated cache load")
                loaded = number(match[1])
            elif "new vector programs" in line:
                match = re.match(r"\[vu-live \+[0-9]+\.[0-9]s\] ([1-9][0-9]*) new vector programs compiled in [0-9]+\.[0-9] s .+, switched in$", line)
                require(match, "invalid compilation record")
                built += number(match[1])
            elif "building failed" in line or "] cannot " in line or "does not load" in line:
                require(False, "compiler failure")
        elif line.startswith("[vif1]") and "programs started on VU1" in line:
            match = re.match(r"\[vif1\] (\d+) programs started on VU1, (\d+) held back until the UNPACKs behind their MSCAL were done$", line)
            require(match and started is None, "invalid or repeated VIF summary")
            started = number(match[1])
            require(number(match[2]) <= started, "invalid deferred count")
    require(started, "missing VU activity")
    affected = [r for r in rows if r["interpreted"]]
    total = sum(r["interpreted"] for r in affected)
    peak = max(affected, key=lambda r: r["interpreted"], default=None)
    status = "different" if built or total > budget else "match" if loaded else "inconclusive"
    # The VIF summary includes the unmeasured first field. Never infer a hit rate.
    return dict(status=status, loaded=loaded, built=built, vif_started=started, interpreted=total,
                affected=len(affected), first_affected=affected[0]["frame"] if affected else None,
                peak=peak["interpreted"] if peak else 0, peak_frame=peak["frame"] if peak else None,
                fields=[rows[0]["frame"], rows[-1]["frame"]])
