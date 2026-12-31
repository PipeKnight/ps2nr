# Depth values that may come late

Some games ask the graphics chip whether something is hidden, most often the sun: they read a few depth values back and look at them later. On a PC such
a read stops the game until the graphics card has drawn everything before it. If the game looks at the values only in its next picture, the read can
return at once and the values can follow while the game goes on. The game sees the same values at the same point of its program.

Nothing happens unless a game names its addresses. A wrong address gives the game wrong values, so take them only from the program you have looked at.

| Case | Setting | Example |
|---|---|---|
| One function looks at the values, in main memory | `eerecomp --late-depth CODE,DATA,BYTES` | Enthusia |
| Two such places, `STEP` bytes apart | `eerecomp --late-depth CODE,DATA,BYTES,STEP` | Rumble Racing |
| A row goes to the scratchpad and only the answer is stored | `PS2_LATE_SUN=PLACE,STORE,X,CODE...` | the first two WRC games |
| The game counts up to 16 x 16 values of 16 bits and stores the share | `PS2_LATE_COUNT=PLACE,ANSWER,STORE,CODE...` | Racing Battle: C1 Grand Prix |

All numbers are hexadecimal. `runtime/include/ps2/late_depth.hpp` says what each one means. For the last two, code translated beforehand also needs
`eerecomp --probes` with the same addresses; code translated while the game runs gets them by itself.

- `PS2_LATE_DEPTH=0` waits at every read, as without this.
- `PS2_LATE_DEPTH=test` leaves a wrong pattern in place of the values until they are due and prints `came late` in the log. Compare pictures and sound
  with a run that waits: a difference means that something else looks at the values too. It needs the drawing thread, so `PS2_THREADS=1` without a window.
- `PS2_LATE_DEPTH_AGE=1` gives `--late-depth` the values of the read before the last one. Then nothing waits at all, but the sun goes and comes one
  picture later. That changes what the game sees; it is off unless a profile chooses it.

A saved state, a loaded state, a reset and a change of the renderer first finish what is on its way.

Tests, without a game: `ps2latedepthtest`, `ps2latedepthviewstest`, `ps2latesuntest wrc1`, `ps2latesuntest wrc2` and `ps2latecounttest`.
