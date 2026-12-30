"""Every game SDK: what is in it, the progress its setup reports, its sound device recovery and its scale planner. No game needed."""
import hashlib, os, subprocess, sys, tempfile, zipfile
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)
sys.path.insert(0, str(ROOT))
from scripts.export_backend import export, achievement_identity
rev = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
profiles = sorted(Path("profiles").glob("*.diff"))
assert len(profiles) == 22
work = tempfile.TemporaryDirectory()
folder = Path(work.name)
forbidden = ("pcsx2-gs/", "runtime/src/gs/pcsx2/", "tests/spu2_diff/", "tests/spu2_diff.py",
             "scripts/clean_licenses.ps1", "cmake/pcsx2-gs")
import runpy
test = runpy.run_path(".github/check_fxc.py")
planners = {}
for profile in profiles:
    game = profile.stem
    path = folder / "sdk.zip"
    expected = export(game, rev, path)
    other = folder / "repeat.zip"
    assert export(game, rev, other) == expected
    assert hashlib.sha256(other.read_bytes()).hexdigest() == expected
    with zipfile.ZipFile(path) as z:
        prefix = f"ps2-native-recomp-{rev}/"
        assert len(set(z.namelist())) == len(z.namelist())
        for item in z.infolist():
            assert item.filename.startswith(prefix)
            key = item.filename[len(prefix):]
            assert not key.startswith(forbidden + ("profiles/",)), key
            assert (item.external_attr >> 16) == (0o100755 if key.endswith(".sh") else 0o100644)
        for key in ("LICENSE", "host/rcheevos-LICENSE.txt", "runtime/src/ipu/NOTICE"):
            assert z.read(prefix + key) == Path(key).read_bytes()
        assert z.read(prefix + "PIPEKNIGHT").decode().splitlines() == [game, rev]
        assert z.read(prefix + "host/ra_game.hpp") == achievement_identity(game)
        if game in ("sega-rally-2006", "tokyo-xtreme-racer-drift", "tokyo-xtreme-racer-drift-2"):
            root = folder / ("progress-" + game)
            for name in ("scripts/ninja_steps.sh", "scripts/runtime.sh", "scripts/build_units.sh"):
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_bytes(z.read(prefix + name))
            script = r"""
set -euo pipefail
ROOT=$PWD; build_type=Release; PS2_JOBS=2; ninja_jobs=-j2; PS2_LOWOPT=0
py=(python3); cxx_flags=()
. scripts/ninja_steps.sh
. scripts/runtime.sh
. scripts/build_units.sh
mkdir -p out
touch out/build.ninja
ninja() {
  [[ "$*" == "-C out -j2 $target_expected" ]] || return 23
  for ((i=1; i<=40; i++)); do echo "[$i/40] Building unit"; done
  echo "end $target_expected"
  return "$exit_code"
}
for target_expected in ps2runtime all; do
  if [[ $target_expected == all ]]; then fn=ps2_ninja; first=50; last=88; else fn=runtime_build; first=30; last=50; fi
  for PS2_PROGRESS in 1 0; do
    for exit_code in 0 7; do
      status=0
      "$fn" out "$target_expected" > report 2>&1 || status=$?
      [[ $(tail -1 out/ninja.log) == "end $target_expected" ]]
      if (( exit_code )); then [[ $status != 0 ]]; else [[ $status == 0 ]]; fi
      awk -v enabled="$PS2_PROGRESS" -v start="$first" -v end="$last" '
        $1=="progress" {
          value=int($2*100+0.5)
          if (!enabled || (!seen && value!=start) || value<previous || value>end) exit 1
          previous=value; seen++
        }
        END {if (enabled && (seen<2 || previous!=end)) exit 1}' report
    done
  done
done
"""
            subprocess.run(["bash", "-s"], cwd=root, input=script.encode(), check=True, timeout=45)
            print("Setup progress passed:", game)
        if game == "r-racing-evolution":
            root = folder / "sound-device"
            for name in ("tests/sound_device.cpp", "host/sound_device.hpp"):
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_bytes(z.read(prefix + name))
            subprocess.run(["clang++", "-std=c++20", "-pthread", "-fsanitize=undefined",
                            "-fno-sanitize-recover=all", "tests/sound_device.cpp", "-o", "device"],
                           cwd=root, check=True)
            subprocess.run(["./device"], cwd=root, check=True, timeout=60)
        if game != "auto-modellista":
            body = test["planner"](z.read(prefix + "runtime/src/gs/gpu/gpu.cpp").decode())
            planners.setdefault(body, []).append(game)
        # a switch that is read before main() never sees a line of switches.txt
        root = folder / ("early-" + game)
        z.extractall(root, [n for n in z.namelist() if n[len(prefix):].startswith(("host/", "runtime/", "tests/"))])
        early = subprocess.run([sys.executable, "-B", "tests/switch_early.py"], cwd=root / prefix, capture_output=True, text=True, timeout=120)
        assert early.returncode == 0, game + ": " + early.stdout + early.stderr
    print(game, expected, flush=True)
test["check"](planners)
