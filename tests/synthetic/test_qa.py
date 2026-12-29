"""Use only synthetic evidence. The offline checks must also reject bad inputs."""
from contextlib import redirect_stdout
from io import StringIO
import json
import os
from pathlib import Path
import tempfile
import unittest

from tools.qa.__main__ import main
from tools.qa.common import Invalid
from tools.qa.performance.frames import benchmark, check_cache, read_frames
from tools.qa.replay.recording import check_card, compare, read_recording


START = """ps2-inputs 1
check-every 15 slices 64
pal 1
game-dir private-name
start state private-name.state frame 29
rtc 1700000000
card file
p1 30 0000 128 128 128 128 0 0 1
p2 30 0000 128 128 128 128 0 0 0
"""
EXTRA = """p3 30 4000 128 128 128 128 0 0 1 32 191
p4 30 0000 128 128 128 128 0 0 1
"""
END = """h 30 deadbeef
p1 35 4000 128 128 128 128 0 0 1
h 45 00abc123
e 46
"""
FOUR = START + EXTRA + END
FRAMES = """frame wall_ms cpu_ms wait_window_ms wait_sound_ms shapes interpreted audio_ms
31 20.00 30.12 5.00 1.00 98 0 32
32 120.00 41.00 7.00 1.00 50 0 15
33 20.00 28.00 9.00 1.00 56 0 0
"""
LOAD = "[vu-live +0.1s] loaded 20 compiled vector programs from 2 files in private-name\n"
BUILD = "[vu-live +1.0s] 2 new vector programs compiled in 0.8 s (1 with jump targets; generate 0.1, compile 0.5, link 0.2), switched in\n"
VIF = "[vif1] 350 programs started on VU1, 0 held back until the UNPACKs behind their MSCAL were done\n"


def recording(text):
    return read_recording(StringIO(text))


class ReplayTests(unittest.TestCase):
    def test_old_two_pad_defaults_and_private_paths(self):
        old = START + END
        explicit = old.replace("card file", "pace 1\ncard file").replace("0 0 1\n", "0 0 1 255 255\n")
        self.assertEqual(compare(recording(old), recording(explicit.replace("private-name", "other")))["status"], "match")

    def test_power_on_and_pace(self):
        run = FOUR.replace("state private-name.state frame 29", "power-on frame 0")
        run = run.replace(" 30 ", " 1 ").replace("h 1 ", "h 15 01010101\nh 30 ")
        changed = run.replace("card file", "pace 1 copy once\ncard file")
        result = compare(recording(run), recording(changed))
        self.assertEqual(result["settings_differ"], ["pace"])
        self.assertEqual(result["status"], "inconclusive")

    def test_independent_player_pressure_and_connection(self):
        for old, new, port, field in (("32 191", "31 191", "p3", "cross"), ("32 191", "32 190", "p3", "square"),
                                      ("0 0 1\nh 30", "0 0 0\nh 30", "p4", "connected")):
            with self.subTest(field=field):
                result = compare(recording(FOUR), recording(FOUR.replace(old, new)))
                self.assertEqual(result["first_pad"], dict(frame=30, port=port, fields=[field]))
                self.assertIsNone(result["first_checkpoint"])
                self.assertEqual(result["status"], "inconclusive")

    def test_checkpoint_only(self):
        result = compare(recording(FOUR), recording(FOUR.replace("00abc123", "ffffffff")))
        self.assertEqual(result["first_checkpoint"], 45)
        self.assertIsNone(result["first_pad"])
        self.assertEqual(result["status"], "different")

    def test_bad_evidence(self):
        for old, new in (("32 191", "32 256"), ("32 191", "32"), ("p3 30", "p3 31"),
                         ("p4 30", "p5 30"), ("p4 30", "p3 30"), ("pal 1", "pal 0\npal 1"),
                         ("e 46", "e 60"), ("h 45", "h 44"), ("e 46", ""), ("e 46", "e 46\ne 46"),
                         ("slices 64", "slices 63"), ("deadbeef", "deadbee"), ("h 30 deadbeef\n", "")):
            with self.subTest(old=old, new=new), self.assertRaises(Invalid):
                recording(FOUR.replace(old, new))

    def test_cli_privacy_and_exit_codes(self):
        with tempfile.TemporaryDirectory() as tmp:
            a, b = Path(tmp) / "private-name", Path(tmp) / "candidate"
            a.write_text(FOUR)
            for text, code in ((FOUR, 0), (FOUR.replace("00abc123", "ffffffff"), 1),
                               (FOUR.replace("191", "private-name"), 2), (FOUR.replace("191", "190"), 2)):
                b.write_text(text)
                with redirect_stdout(StringIO()) as output:
                    self.assertEqual(main(["check-determinism", str(a), str(b)]), code)
                self.assertNotIn("private-name", output.getvalue())
                self.assertIn("status", json.loads(output.getvalue()))


class CardTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.cards = [Path(tmp.name) / f"{n}.ps2" for n in ("before", "reference", "trial")]
        self.backup = Path(tmp.name) / "trial.backups" / "trial_2000-01-01_12-00-00.ps2"
        self.backup.parent.mkdir()
        for p in self.cards:
            p.write_bytes(b"before")

    def test_first_write(self):
        self.assertFalse(check_card(*self.cards)["updated"])
        for p in self.cards[1:]:
            p.write_bytes(b"after")
        with self.assertRaisesRegex(Invalid, "backup count"):
            check_card(*self.cards)
        self.backup.write_bytes(b"wrong")
        with self.assertRaisesRegex(Invalid, "incorrect first-write"):
            check_card(*self.cards)
        self.backup.write_bytes(b"before")
        self.assertEqual(check_card(*self.cards)["status"], "match")
        self.cards[2].write_bytes(b"changed")
        self.assertEqual(check_card(*self.cards)["status"], "different")

    def test_aliases(self):
        with self.assertRaisesRegex(Invalid, "independent"):
            check_card(*self.cards[:2], self.cards[0])
        os.link(self.cards[0], self.backup)
        with self.assertRaisesRegex(Invalid, "independent"):
            check_card(*self.cards)


class FrameTests(unittest.TestCase):
    def test_interval_and_nearest_rank(self):
        rows = read_frames(StringIO(FRAMES))
        result = benchmark(rows, 31, 33, 2)
        self.assertEqual(result["worst_window"], [31, 32])
        self.assertEqual(result["worst_mean_ms"], 70)
        self.assertEqual([result[k] for k in ("median_ms", "p95_ms", "p99_ms")], [20, 120, 120])
        self.assertEqual(result["mean_ms"]["wait_window_ms"], 7)
        self.assertEqual(benchmark(rows, 32, 33, 1)["worst_window"], [32, 32])
        with self.assertRaises(Invalid):
            benchmark(rows, 30, 33, 1)

    def test_optional_card_column(self):
        lines = FRAMES.splitlines()
        rows = read_frames([lines[0] + " card_ms", lines[1] + " 1.25"])
        self.assertEqual(rows[0]["card_ms"], 1.25)

    def test_corrupt_rows(self):
        for old, new in (("30.12", "nan"), ("30.12", "-3"), ("30.12", ""), ("33 20.", "34 20."),
                         ("interpreted", "frame"), ("50 0 15", "50 -1 15")):
            with self.subTest(old=old, new=new), self.assertRaises(Invalid):
                read_frames(StringIO(FRAMES.replace(old, new)))

    def test_warm_cache_and_burst(self):
        rows = read_frames(StringIO(FRAMES))
        self.assertEqual(check_cache(rows, [LOAD, VIF], 0)["status"], "match")
        self.assertEqual(check_cache(rows, [VIF], 0)["status"], "inconclusive")
        self.assertEqual(check_cache(rows, [LOAD, BUILD, VIF], 0)["status"], "different")
        rows[1]["interpreted"] = 17
        result = check_cache(rows, [LOAD, VIF], 0)
        self.assertEqual((result["status"], result["peak_frame"], result["peak"]), ("different", 32, 17))
        self.assertEqual(check_cache(rows, [LOAD, VIF], 17)["status"], "match")

    def test_missing_or_corrupt_cache_evidence(self):
        for log in ([LOAD], [LOAD, VIF, VIF], [LOAD, LOAD, VIF], [LOAD.replace("20", "?"), VIF],
                    [LOAD, BUILD.replace("2 new", "x new"), VIF], [LOAD, VIF.replace("0 held", "900 held")]):
            with self.subTest(log=log), self.assertRaises(Invalid):
                check_cache(read_frames(StringIO(FRAMES)), log, 0)
