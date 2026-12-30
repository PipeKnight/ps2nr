"""scripts/cxx.sh: which vector instructions a build gets, asked of a made-up compiler that knows no more than the processor named here."""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SSE = "#define __SSE2__ 1"


@unittest.skipIf(os.name == "nt", "the made-up compiler is a shell script")
class Simd(unittest.TestCase):
    def flags(self, macros, **env):
        with tempfile.TemporaryDirectory() as folder:
            (Path(folder) / "scripts").mkdir()
            shutil.copy(ROOT / "scripts/cxx.sh", Path(folder) / "scripts")
            cxx = Path(folder) / "clang++"
            lines = "\\n".join(macros)
            cxx.write_text(f"#!/bin/sh\ncase \"$*\" in *-dM*) printf \"{lines}\\n\" ;; esac\n")
            cxx.chmod(0o755)
            clean = {k: v for k, v in os.environ.items() if k not in ("PS2_SIMD", "PS2_AVX2", "CXXFLAGS", "CXX")}
            said = subprocess.run(["bash", "-euo", "pipefail", "-c", ". scripts/cxx.sh; printf \"flags:%s\\n\" \"${cxx_flags[@]}\""], cwd=folder, text=True,
                                  capture_output=True, env={**clean, "ROOT": folder, "CXX": str(cxx), "PS2_CCACHE": "0", **env})
            self.assertEqual(said.returncode, 0, said.stderr)
            return next(line for line in said.stdout.splitlines() if line.startswith("flags:-DCMAKE_CXX_FLAGS="))

    def expect(self, line, level, contract=True):
        self.assertEqual([f in line for f in ("-mavx2", "-msse4.1", "-ffp-contract=off")], [level == "avx2", level == "sse4.1", contract], line)

    def test_the_processor_decides(self):
        self.expect(self.flags([SSE, "#define __SSE4_1__ 1", "#define __AVX2__ 1"]), "avx2")
        self.expect(self.flags([SSE, "#define __SSE4_1__ 1"]), "sse4.1")
        self.expect(self.flags([SSE]), "sse2", contract=False)
        self.expect(self.flags(["#define __aarch64__ 1"]), "none", contract=False)

    def test_a_level_can_be_forced(self):
        every = [SSE, "#define __SSE4_1__ 1", "#define __AVX2__ 1"]
        for level in ("sse2", "sse4.1", "avx2"):
            for macros in ([SSE], every):
                self.expect(self.flags(macros, PS2_SIMD=level), level)
                self.expect(self.flags(macros, PS2_SIMD=level, PS2_AVX2="0"), level)

    def test_the_old_switch_still_works(self):
        every = [SSE, "#define __SSE4_1__ 1", "#define __AVX2__ 1"]
        self.expect(self.flags(every, PS2_AVX2="0"), "sse2", contract=False)
        self.expect(self.flags([SSE], PS2_AVX2="1"), "avx2")


if __name__ == "__main__":
    unittest.main()
