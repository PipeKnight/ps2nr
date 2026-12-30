"""Step 2 of the new-game test (docs/new-game.md): the right disc, another game, an edition nobody has tried, an image that ends too early, and
files that are no PlayStation 2 disc. Every image is made up here, and the list of discs comes through the capability report as in an export.

    python3 tests/disc_check.py --program build/ci/ps2disccheck
"""
import argparse
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
import mkiso  # noqa: E402
from capabilities import text  # noqa: E402
from game_profile import parse  # noqa: E402

PROFILE = '''schema = 1
game = "example-game"
title = "Example Game: Zoë"
[[disc]]
serial = "SLES-00000"
tested = ["1.00", "1.02"]
[[disc]]
serial = "SLUS-00001"
also = ["LOADER.00"]
[[disc]]
serial = "SLPM-00002"
boot = "MAIN.ELF"
tested = ["1.01"]
'''
CNF = b'BOOT2 = cdrom0:\\%s;1\r\nVER = VERSION\r\nVMODE = PAL\r\n'


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--program', required=True)
    program = str(Path(parser.parse_args().program).resolve())
    failed = []
    with tempfile.TemporaryDirectory(prefix='disc check ') as temp:
        work = Path(temp)
        profile = parse(PROFILE, 'example-game')
        (work / 'report').write_text(text([], [], profile['title'], profile['discs']), encoding='utf-8', newline='\n')
        (work / 'none').write_text(text([], [], 'engine', []), encoding='utf-8', newline='\n')
        big = work / 'ZDATA.BIN'  # behind SYSTEM.CNF, as on most discs
        big.write_bytes(bytes((3 << 20) - 100))

        def image(boot, version='1.00', cnf=CNF):
            (work / boot).write_bytes(b'\x7fELF\x01\x01\x01' + bytes(100))
            return bytes(mkiso.build(str(work / boot), [str(big)], cnf.replace(b'VERSION', version.encode())))

        def expect(name, data, verdict, *words, report='report'):
            file = work / 'an image.iso'
            file.write_bytes(data)
            run = subprocess.run([program, file.name, report], cwd=work, capture_output=True)
            said = run.stdout.decode('utf-8').rstrip('\r\n')
            good = verdict in ('played', 'untried', 'unlisted')
            if said.split('\t')[0] != verdict or run.returncode != (0 if good else 1) or not all(w in said for w in words) or '\n' in said:
                failed.append(f'{name}: expected {verdict} with {words}, got {run.returncode}: {said!r} {run.stderr.decode("utf-8", "replace")[-300:]}')

        right = image('SLES_000.00')
        expect('the right disc', right, 'played', 'SLES-00000\t1.00\t', 'Example Game: Zoë')
        expect('its other version', image('SLES_000.00', '1.02'), 'played')
        expect('a version nobody has played', image('SLES_000.00', '1.01'), 'untried', 'only 1.00, 1.02')
        expect('part of a version is not the version', image('SLES_000.00', '1.0'), 'untried')
        expect('no version', image('SLES_000.00', cnf=b'BOOT2 = cdrom0:\\%s;1\r\n'), 'untried')
        expect('an edition nobody has played', image('SLUS_000.01'), 'untried', 'SLUS-00001', 'nobody has played this edition')
        expect('a program with a name of its own', image('MAIN.ELF', '1.01'), 'played', 'SLPM-00002\t1.01')
        expect('a language menu in front', image('LOADER.00'), 'untried', 'SLUS-00001\t1.00')
        expect('part of a name is not the name', image('LOADER.0'), 'other', 'LOADER.0,')
        expect('lower case, tabs, a mark in front', image('SLES_000.00', cnf=b'\xef\xbb\xbfver\t=\t1.00\nboot2\t=\tcdrom0:\\sles_000.00;1\n'), 'played')
        expect('another game', image('SLUS_123.45', '2.00'), 'other', 'SLUS-12345, version 2.00', '"SMOKETEST"', 'needs one of these discs: SLES-00000, SLUS-00001, SLPM-00002')
        expect('no list', right, 'unlisted', 'SLES-00000', report='none')

        # cut near the end of the last file, in its middle, and inside the first file
        for cut in len(right) - 101, len(right) // 2, 21 * 2048 + 1:
            expect(f'cut at {cut}', right[:cut], 'incomplete', 'ends too early')
        expect('another game, cut', image('SLUS_123.45')[:-4096], 'incomplete', 'SLUS-12345')
        expect('only padding is missing', right[:-100], 'played', 'less than 1 MB shorter than the disc, but all files are there')
        longer = bytearray(right)
        struct.pack_into('<I', longer, 16 * 2048 + 80, len(right) // 2048 + 1500)
        expect('only the empty end is missing', longer, 'played', '3 MB shorter than the disc, but all files are there')

        expect('PlayStation 1', image('SLES_000.00', cnf=b'BOOT = cdrom:\\%s;1\r\n'), 'no-disc', 'PlayStation 1')
        expect('a film disc', image('SLES_000.00', cnf=b'nothing here\r\n'), 'no-disc', 'no PlayStation 2 game disc')
        expect('nothing', b'', 'no-disc', 'empty')
        for name, head, words in (('chd', b'MComprHD', 'CHD'), ('cso', b'CISO', 'CSO'), ('zip', b'PK\x03\x04', 'archive'),
                                  ('raw', b'\x00' + b'\xff' * 10 + b'\x00', '2352'), ('text', b'hello', 'no ISO 9660')):
            expect(name, head + bytes(40000), 'no-disc', words)
        expect('short', b'hello', 'no-disc')
        # damaged file systems must end with an answer, whatever it is
        for at in range(16 * 2048, 21 * 2048, 97):
            broken = bytearray(right)
            broken[at:at + 4] = b'\xff\xff\xff\x7f'
            (work / 'broken').write_bytes(broken)
            run = subprocess.run([program, 'broken', 'report'], cwd=work, capture_output=True, timeout=60)
            if run.returncode not in (0, 1) or run.stdout.count(b'\t') != 3:
                failed.append(f'broken at {at}: ended with {run.returncode}')
    for line in failed:
        print('FAIL', line)
    print(f'disc check: {len(failed)} failed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
