"""Exercise rollback and replay the same controller recording at both prediction depths."""
import filecmp
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools.qa.replay.recording import compare, read_recording
from tools.qa.performance.runs import input_id


def main(executable):
    env = dict(os.environ, PS2_GS="cpu", PS2_GS_PCSX2="0", PS2_MULTITAP="0")
    subprocess.run([executable], env=env, check=True, timeout=90)
    for ports in (2, 4):
        replay(executable, dict(env, PS2_MULTITAP=str(int(ports == 4))), ports)


def replay(executable, env, ports):
    subprocess.run([executable, "disk-pads"], env=env, check=True, timeout=90)
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        control = root / "control.inputs"
        subprocess.run([executable, "0", control, root / "control.state"], env=env, check=True, timeout=90)
        inputs = root / "pad.inputs"
        for depth in (0, 1, 2):
            state = root / f"{depth}.state"
            run = subprocess.run([executable, str(depth), inputs, state],
                                  env=dict(env, PS2_QA_RUN=str(depth + 1)), capture_output=True, text=True, timeout=90)
            print(run.stdout, end="")
            if run.returncode or (depth and "4 checkpoints all equal" not in run.stderr):
                raise RuntimeError(run.stderr)
            if not depth:
                with control.open() as a, inputs.open() as b:
                    first, second = read_recording(a), read_recording(b)
                result = compare(first, second)
                if result["status"] != "match" or len({p for _, p in first.pads}) != ports:
                    raise RuntimeError(result)
                if ports == 4:
                    lines = inputs.read_text().replace(" 32 191\n", " 33 191\n").splitlines()
                    mismatch = compare(first, read_recording(lines))
                    if mismatch["first_pad"] != dict(frame=10, port="p3", fields=["cross"]):
                        raise RuntimeError(mismatch)
            if depth and not filecmp.cmp(root / "0.state", state, shallow=False):
                raise RuntimeError(f"machine states differ at depth {depth}")
            if depth:
                marker = (f"[qa] replay={input_id(inputs.read_bytes())} rtc={first.settings['rtc']} "
                          f"pal={first.settings['pal']} ports={ports}")
                if run.stderr.splitlines().count(marker) != 1:
                    raise RuntimeError("replay identity differs from the original recording")
        print(f"{ports} ports: independent recordings, four checkpoints and frame 45 states match at both depths.")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
