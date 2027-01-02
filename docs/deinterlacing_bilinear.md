# Deinterlacing and bilinear filter

The quick menu (`F1`) has two rows for the picture (`runtime/src/gs/gpu/blit.wgsl`): **Deinterlace** and
**Bilinear filter**. A change shows at once and is written to `games/<name>/keys.ini`. With both on `auto`, the default, the picture is
exactly what it was before these rows existed.

## Deinterlace

| Option | What it does |
|---|---|
| `auto` (default) | An interlaced game that sends half pictures: each is averaged with the one before it. Other pictures are left alone. |
| `off` | The half picture alone. |
| `blend` | Every picture is blended over three of its own lines (0.25 / 0.5 / 0.25), against comb lines in films and on interlaced text screens. It softens the picture. |

`blend` never mixes in the picture before. A picture bigger than the window (a high inner resolution in a small window) is averaged down to
the window's size anyway; there `blend` adds nothing. With the environment variable `PS2_NO_DEINTERLACE` set, `auto` does the same as `off`.

### What moves comes from one field

With `auto`, what moves in an interlaced game shows twice, because two moments are averaged. Two settings for a game's `switches.txt` help, both off by
default (`runtime/src/gs/field_motion.hpp` has the rule):

| Setting | What it does |
|---|---|
| `PS2_FIELD_MOTION=1` | Two fields are averaged only where the picture stands still. What moves comes from the newest field. Lettering that has stood still for 3/4 of a second stays complete, whatever moves behind it. |
| `PS2_FIELD_MOTION=2` | The same, for games whose digits change with every picture: lettering counts as still only when both kinds of field have stood still. |
| `PS2_FIELD_LINES=1` | The odd field lies half a line lower, as on a TV. Only for games that draw every second field half a line lower; for others the picture gets softer. |

A game needs the first when it draws a new picture for every field, 50 or 60 a second. One that draws 25 or 30 would only get a coarser picture. At 1x what
moves then has half the lines; from 2x on it has all of them. The graphics card keeps two fields more: 4 MB at 1x, 16 MB at 2x, 64 MB at 4x. A card without
room for them averages two fields everywhere, as without the setting, and says so in the log.

On an NVIDIA RTX 4000 SFF the same rule cost Wangan Midnight 1 % at 1x, 3 % at 2x and 8 % at 4x of the card's time for a picture, with a window of only 64x48.
In Battle Gear 3 it took at most 0.3 of 11.9 ms, at 4x with a full 1920x1080 window. Both were measured in the games' own projects, not with ps2nr.
Weak cards are not measured.

## Bilinear filter

For the **Soft** and **Crisp** looks (`F2`). The Sharp looks enlarge the picture in their own way, so with them the row is dim.
With **FSR 1** the row is **FSR sharpening** instead: `strong` (the default), `medium`, `light` or `off`.

| Option | What it does |
|---|---|
| `auto` (default) | As the look says: Soft looks smooth, Crisp looks sharp. |
| `off` | The nearest pixel, nothing blended. |
| `smooth` | A plain blend between neighbouring pixels. |
| `sharp` | Every pixel stays a square, only its border blends. |

A picture bigger than the window does not use the filter (see above).

## `keys.ini`

```ini
deinterlace = blend
bilinear = smooth
```

A line that is missing means `auto`.

## Tests

```
cmake --build build/native-<game> --target ps2videofiltertest ps2blitlookstest
```

`ps2fieldwindowtest` compares the pictures of a window with the rule of `PS2_FIELD_MOTION` on the processor. `ps2videofiltertest` checks the menu rows and the `keys.ini` lines. `ps2blitlookstest runtime/src/gs/gpu/blit.wgsl [<older blit.wgsl>]` draws a
made-up picture with every look and option into a texture (it needs a graphics chip, but no window and no game) and, with a second shader file,
compares the pixels of the default settings with it.
