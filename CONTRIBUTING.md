# Working on ps2nr

The [roadmap](ROADMAP.md) says what comes next, and the [new-game test](docs/new-game.md) says what everything is measured by.

## Changes

- One topic, one commit. Say what players or developers notice and what was tested.
- Rebase just before pushing, and run the quick checks that fit the change on the new base. Documents need none. The long checks run on GitHub afterwards.
- A shared change names the profiles it affects. `python3 scripts/check_profiles.py --control REVISION` lists every exported file that differs.
- A new shared part comes with a test that needs no game. Add it to `tests/suite.txt`, then CI runs it on Linux, macOS and Windows.
- Never add disc images, game data, generated game code, saves, captures, player logs or personal paths.
- The code is under the MIT license. Take other people's work only when its license allows it, keep their notices and credit them in the README. No GPL code.

## When `main` is red

`main` may be red for a short time. New code does not wait for a finished run. Whoever broke it repairs it soon with a new commit, before other work piles up on it. Revert only when the repair takes long or others cannot work.

## Which commit a game may take

Only a commit whose whole CI is green, including the nightly run over all profiles. That applies to every release and to every SDK that a game takes. A random state of `main` is not enough. These commits are listed here:

| Commit | Date | CI runs |
|---|---|---|
| None yet. No nightly run has finished so far. | | |
