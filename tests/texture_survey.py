"""The texture survey (scripts/texture_survey.py) without a game: its PNG files, the changed textures and the comparison of pictures."""
import importlib.util
from pathlib import Path
import sys
import tempfile

spec = importlib.util.spec_from_file_location('texture_survey', Path(__file__).resolve().parent.parent / 'scripts/texture_survey.py')
survey = importlib.util.module_from_spec(spec)
spec.loader.exec_module(survey)
failed = 0


def check(good, what):
    global failed
    failed += not good
    print('ok  ' if good else 'FAIL', what, flush=True)


with tempfile.TemporaryDirectory(prefix='texture-survey-') as temp:
    folder = Path(temp)
    rows = [bytes([1, 2, 3, 255, 9, 8, 7, 0]), bytes([5] * 8)]
    survey.write_png(folder / 'a.png', 2, 2, rows, 4)
    check(survey.read_png(folder / 'a.png') == (2, 2, rows), 'a texture comes back as it was written')
    check(survey.painted(2, 2, rows)[2][0] == bytes([255, 0, 255, 255, 255, 0, 255, 0]), 'a painted texture keeps its transparency')
    width, height, twice = survey.large(2, 2, rows)
    check((width, height, len(twice), twice[0], twice[1]) == (4, 4, 4, rows[0][:4] * 2 + rows[0][4:] * 2, twice[0]), 'a large texture has every pixel four times')
    one, two = folder / 'one', folder / 'two'
    for place, last in ((one, 10), (two, 200)):
        place.mkdir()
        (place / 'frame_1.ppm').write_bytes(b'P6\n4 2\n255\n' + bytes([10] * 12 + [last] * 12))
        (place / 'frame_2.ppm').write_bytes(b'P6\n4 2\n255\n' + bytes([7] * 24))
    said = survey.compare(one, two)
    check(said.startswith('2 pictures, 1 identical, 25.0 % of the pixels changed'), f'the comparison counts pictures and pixels: {said}')
    (folder / 'textures_index.tsv').write_text('# key_hex\twidth\n# sent-as\t1\n00000000000000ab\t8\t16\t5\t6\t00000000000000ab.png\n')
    check(survey.names_of(folder) == {'00000000000000ab': (8, 16)}, 'the list of textures is read')
print(f'texture survey: {failed} failed')
sys.exit(1 if failed else 0)
