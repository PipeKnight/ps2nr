"""Replay, host and frame evidence must agree before any times are compared."""
from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import tempfile
import unittest

from tools.qa.__main__ import main
from tools.qa.performance.frames import HEADER
from tools.qa.performance.runs import FILES, MANIFEST, input_id


INPUTS = """ps2-inputs 1
check-every 15 slices 64
pal 1
game-dir private-name
start state initial.state frame 29
rtc 1700000000
card file
p1 30 0000 128 128 128 128 0 0 1
p2 30 0000 128 128 128 128 0 0 0
p3 30 4000 128 128 128 128 0 0 1 32 191
p4 30 0000 128 128 128 128 0 0 1
h 30 deadbeef
h 45 00abc123
e 46
"""
SURFACE = "[gpu] presenting with Mailbox (the surface offers Immediate, Mailbox, Fifo), frame latency default\n"
LOG = """[run] started with: ps2run --window --disc disc --memcard trial.ps2 --load-state initial.state --replay run.inputs
[env] PS2_ variables set: PS2_QA_RUN={run} PS2_FRAME_LOG=frames.csv PS2_SCALE={scale} PS2_KEYS="private-name keys.ini"
[audio] sound device private-name (wasapi), from private-name; the game's sound is 48000 Hz stereo
[audio] when the game runs slower than real time its sound is played slower
[menu] the quick menu: F1 on the keyboard, hold Select then press Start (or Guide) on a controller
[vu-live +0.1s] loaded 20 compiled vector programs from 2 files in private-name
[gpu] private-name (driver) on Vulkan
{surface}[window] presenting through WebGPU
[qa] v1 run={run} size=960x720 hz=60 threads=1 vu=1 audio=1 pace=clock auto=0 hitch=0
[state] loaded frame 29
[qa] replay={tag} rtc=1700000000 pal=1 ports=4
[replay] run.inputs: frames 29 to 46, 2 checkpoints
[qa] gpu submit=1 scale={scale}
[replay] same to the end: frames 29 to 46, 2 checkpoints all equal
[gpu] 17 submits, dispatches: upload 0 display 17 raster 2
[vif1] 350 programs started on VU1, 0 held back until the UNPACKs behind their MSCAL were done
[ee] stopped after 46 frames, 271000000 cycles: the replay is over
[audio] the device got 0.32 s of sound in 0.32 s; the queue ran dry 0 times (about 0.00 s of silence in between), 0 samples dropped
"""


class RunTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name) / "private-name"
        self.root.mkdir()
        for key in (*FILES, "card", "candidate"):
            (self.root / key).write_text(key)
        (self.root / "state").write_bytes(b"PS2STATE\r\0\0\0state")

    def cli(self, *args, code=0, reason=""):
        with redirect_stdout(StringIO()) as output:
            result = main(list(map(str, args)))
        text = output.getvalue()
        self.assertNotIn("private-name", text)
        self.assertEqual(result, code, text)
        report = json.loads(text)
        if code:
            self.assertEqual(report["status"], "inconclusive")
            self.assertNotIn("metrics", report)
            self.assertIn(reason, report["reason"])
        return report

    def capture(self, n, scale=1, ms=20, log=LOG, inputs=INPUTS, change_rows=None):
        d = self.root / str(n)
        d.mkdir()
        data = inputs.encode()
        (d / "run.inputs").write_bytes(data)
        text = log.format(run=n, tag=input_id(data), scale=scale, surface=SURFACE)
        (d / "runner.log").write_bytes(text.replace("\n", "\r\n").encode())
        rows = [f"# ps2nr-qa 1 {n}", " ".join(HEADER)]
        rows += [f"{i} {ms}.00 12 1 2 3 0 45" for i in range(31, 47)]
        if change_rows:
            change_rows(rows)
        (d / "frames.csv").write_text("\n".join(rows) + "\n")
        return d

    def record(self, d, code=0, reason="", **options):
        args = {k: self.root / k for k in (*FILES, "state", "card")}
        args.update(edition="A", machine="private-name", driver="private-name", power="AC",
                    seed=5, cache="warm", phase="driving", first=31, last=45, refresh_millihz=59940)
        args.update(options)
        params = [x for k, v in args.items() if v is not None for x in ("--" + k.replace("_", "-"), v)]
        report = self.cli("manifest", d, *params, code=code, reason=reason)
        if not code:
            self.assertEqual(report["version"], 1)
            text = (d / MANIFEST).read_text()
            self.assertNotIn("private-name", text)
            self.assertNotIn("deadbeef", text)
            self.assertEqual(json.loads(text)["conditions"]["state_version"], 13)
        return d

    def series(self, change="scale", last=None, **options):
        sides = [[], []]
        for n, (side, ms) in enumerate(zip((0, 1, 1, 0, 0, 1), (20, 17, 18, 22, 21, 19)), 1):
            kwargs = dict(last or {}) if n == 6 else {}
            if side and change == "presentation":
                kwargs["log"] = LOG.replace("{surface}", "").replace("WebGPU", "SDL").replace(
                    "PS2_KEYS=", "PS2_SDL_RENDERER=1 PS2_KEYS=")
            d = self.capture(n, 2 if side and change == "scale" else 1, ms, **kwargs)
            config = dict(options) if n == 6 else {}
            if side and change == "build":
                config["exe"] = self.root / "candidate"
            sides[side].append(self.record(d, **config))
        return sides

    def paired(self, sides, change="scale", **expected):
        return self.cli("compare", "--control", *reversed(sides[0]), "--candidate", *sides[1],
                        "--change", change, "--window", 5, **expected)

    def test_paired_statistics_by_run_id(self):
        sides = self.series()
        r = self.paired(sides)
        self.assertEqual((r["status"], r["pairs"], r["fields"]), ("measured", 3, [31, 45]))
        for metric in r["metrics"].values():
            self.assertEqual(metric, dict(control=21, candidate=18, paired_delta=-3, control_variance=1,
                                          candidate_variance=1, delta_variance=1))
        self.paired(sides, "build", code=2, reason="scale")
        sides[0][1] = sides[0][0]
        self.paired(sides, code=2, reason="reused")

    def test_build(self):
        self.paired(self.series("build"), "build")

    def test_presentation(self):
        self.paired(self.series("presentation"), "presentation")

    def test_repeat_and_absent_change(self):
        sides = self.series("repeat")
        self.paired(sides, "repeat")
        self.paired(sides, code=2, reason="absent")
        self.paired([s[:2] for s in sides], code=2, reason="three")
        self.paired([[self.root / str(i) for i in nums] for nums in ((1, 3, 5), (2, 4, 6))],
                    "repeat", code=2, reason="alternate")

    def test_failed_activation_and_incomplete_evidence(self):
        cases = (("PS2_SCALE=1", "PS2_SCALE=2", "scale"),
                 ("PS2_KEYS=", "PS2_GPU_SUBMIT_THREAD=0 PS2_KEYS=", "submission request"),
                 ("PS2_KEYS=", "PS2_GPU_BACKEND=dx12 PS2_KEYS=", "backend"),
                 ("gpu submit=1", "gpu submit=1 scale=1\n[qa] gpu submit=2", "mixed"),
                 ("gpu submit=1", "absent", "submission"), ("display 17", "display 0", "display"),
                 ("loaded frame 29", "loaded frame 28", "state load"),
                 ("ports=4", "ports=2", "recording differs"), ("pal=1", "pal=0", "recording differs"),
                 ("2 checkpoints all", "1 checkpoints all", "divergence"), ("the replay is over", "quit", "stop"),
                 ("hz=60", "hz=75", "refresh"), ("auto=0", "auto=1", "automatic"),
                 ("[vif1]", "[qa] display changed\n[vif1]", "display or focus"),
                 ("[vif1]", "[qa] focus lost\n[vif1]", "display or focus"),
                 ("[menu] the quick menu:", "[menu] the quick menu opens", "settings"),
                 ("the device got", "no summary", "audio summary"), ("PS2_KEYS=", "PS2_SCALE=1 PS2_KEYS=", "ambiguous"),
                 ("[vif1]", "[ee-live +1.0s f32] switched in after 2 seconds\n[vif1]", "EE compilation"),
                 ("[vif1]", "[iop-live +1.0s] compiled 2 hot IOP blocks\n[vif1]", "IOP compilation"))
        for n, (before, after, reason) in enumerate(cases, 10):
            with self.subTest(before=before):
                log = LOG.replace("PS2_SCALE={scale}", "PS2_SCALE=1").replace(before, after)
                self.record(self.capture(n, log=log), code=2, reason=reason)

    def test_bad_rows_and_initial_files(self):
        self.record(self.capture(1, change_rows=lambda r: r.pop()), code=2, reason="coverage")
        self.record(self.capture(2, change_rows=lambda r: r.pop(0)), code=2, reason="missing frame run")
        self.record(self.capture(3, change_rows=lambda r: r.__setitem__(0, "# ps2nr-qa 1 2")), code=2, reason="ID mismatch")
        d = self.capture(4)
        self.record(d, last=46, code=2, reason="interval")
        self.record(d, state=None, code=2, reason="starting state")
        self.record(d, card=None, code=2, reason="card")
        self.record(d, state=self.root / "disc", code=2, reason="state header")
        (d / "run.inputs").write_text(INPUTS.replace("32 191", "31 191"))
        self.record(d, code=2, reason="recording differs")
        self.assertFalse((d / MANIFEST).exists())

    def test_revalidate_private_evidence(self):
        sides = self.series()
        d = sides[1][-1]
        self.record(d, code=2, reason="already exists")
        for file, before, after in ((MANIFEST, '"version": 1', '"version": 2'),
                                    (MANIFEST, '"version": 1', '"version": 1, "version": 1'),
                                    (MANIFEST, '"seed": 5', '"seed": 6'),
                                    ("runner.log", "private-name", "unrelated"),
                                    ("frames.csv", "19.00", "12.00")):
            p = d / file
            original = p.read_bytes()
            p.write_bytes(original.replace(before.encode(), after.encode()))
            self.paired(sides, code=2, reason="manifest")
            p.write_bytes(original)
        self.paired(sides)

    def test_mismatched_trials(self):
        changes = [
            (dict(driver="other"), "driver"), (dict(phase="menu"), "phase"), (dict(cache="cold"), "warm"),
            (dict(last=dict(inputs=INPUTS.replace("32 191", "31 191"))), "frame 30 on p3"),
            (dict(last=dict(inputs=INPUTS.replace("00abc123", "00abc124"))), "frame 45"),
        ]
        for old, new, reason in (("PS2_KEYS=", "PS2_PACE=clock PS2_KEYS=", "options"),
                                 ("private-name (driver)", "other (driver)", "adapter"),
                                 ("PS2_KEYS=", "PS2_HITCH_LOG=10 PS2_KEYS=", "uninstrumented"),
                                 ("PS2_KEYS=", "PS2_AUDIO_DUMP=x PS2_KEYS=", "uninstrumented"),
                                 ("--window", "--window --trace-io", "uninstrumented"),
                                 ("hz=60", "hz=0", "refresh"), ("submit=1", "submit=0", "submit")):
            changes.append((dict(last=dict(log=LOG.replace(old, new))), reason))
        for i, (kwargs, reason) in enumerate(changes):
            with self.subTest(reason=reason):
                self.root = self.root.parent / f"case{i}"
                self.root.mkdir()
                for p in (self.root.parent / "private-name").iterdir():
                    (self.root / p.name).write_bytes(p.read_bytes())
                self.paired(self.series(**kwargs), code=2, reason=reason)
