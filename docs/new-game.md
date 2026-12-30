# What a new game gets: the acceptance test

**30 December 2026 · [Roadmap](../ROADMAP.md) · [Feature audit](game-feature-audit.md)**

My goal for ps2nr: when another PS2 game is added, its developer at once has a complete modern PC port, with all the shared settings for graphics, sound, controls, saves, performance, diagnostics and accessibility. This page turns that sentence into a test. A milestone counts only as far as it moves this test.

## The test

Someone adds a game. They write down how to recognise its disc and what to call it. They write no C++, no patch and no game address. An illustration:

```toml
schema = 1
game = "example-game"
title = "Example Game"

[[disc]]
serial = "SLES-00000"
boot = "SLES_000.00"
```

From that alone, all of the following has to hold.

| Step | What is done | Passes when |
|---|---|---|
| 1. Export | The SDK is exported from the almost empty profile. | It equals the engine at the same revision, apart from the files that name the game and revision. Two exports are identical. A misspelt name is refused. |
| 2. Recognise | The runner is given the right disc, another game, an edition nobody has tried and an image that ends too early. | The right disc starts. The others are named and explained. An unknown edition never gets hooks that depend on addresses. |
| 3. Report | The runner prints its capability report. | Every feature in the list below appears exactly once as **working**, **unavailable** with a reason, or **needs a game adapter**. A missing, repeated or unknown entry fails. |
| 4. Prove | Each feature reported as working is compared with its test. | A named test without game data exists and passes. A claim without a test fails. |
| 5. Settings | Every shared setting is changed in the F1 menu with keyboard and controller, then the program is restarted. | The value is in `keys.ini`, is used after the restart, and gives way to the command line and environment. A setting that needs a restart says so. |
| 6. Install | The packaged program sets up a made-up disc in a folder with spaces, brackets and an umlaut, is closed at every step and is started again. | The player chooses the folder, sees progress, and the next start goes on. Nothing stays running. A second start is refused while the game runs. |
| 7. Without an adapter | An adapter is taken away, or its signature does not match. | Its features report **needs a game adapter** and the game plays on with the original behaviour. |
| 8. A real game | A private trial with the original disc: first start, one race or level, a save, a restart, a reload. | It plays without code for this game, or each piece of code it needed is listed as a gap in the engine or as knowledge that belongs in an adapter. |

Two numbers go into every report: how many features work without an adapter, and how many lines of game-specific code step 8 needed. The first should rise, the second should fall.

**Status.** Step 1 can be tried now with `python scripts/export_backend.py GAME FULL_COMMIT OUTPUT.zip --new-game`. Steps 2 to 7 are not automated yet. They arrive with the profile schema and capability report (Milestone 1), the shared settings (Milestone 3) and the shared setup (Milestone 3). Step 8 has not been run.

**Trial games.** WRC (2001) and WRC II Extreme are new ports that still use the older engine. They are the natural cases for step 8: one starts from an ordinary boot program, the other unpacks its program into memory. I use them for trial exports only. Neither game is switched to ps2nr, and the released games stay where they are. Because both are racing games of one series, a game of another kind has to follow before I call the goal reached.

## What counts as an adapter

A feature needs an adapter only when the engine cannot know the answer: which camera is active, which words of memory hold a time step, which button is the brake, whether the car is in a race. Anything a developer would otherwise copy from another port belongs in the engine. The core stays free of racing code. Racing features sit in an optional layer and report **needs a game adapter** or stay out of the report of a game without that genre.

## The list, and where it stands

Read from the source at [196428e](https://github.com/PipeKnight/ps2nr/tree/196428e440a98c045c738f5f9bc708360ee2faf0) for a game without a profile. I have not yet tried a game this way. "Present" therefore means that the code is there, not that step 4 has been passed.

| Area | Feature | Without a profile today |
|---|---|---|
| Controls | Keyboard, mouse, up to four controllers, rebinding in F1, reconnecting | Present |
| Controls | Analog pressure; optional racing triggers with free face buttons | Present, but the trigger layout can only be chosen with `PS2_PAD_PROFILE` |
| Controls | Trigger travel matched to the game | Needs an adapter: the range is measured per game. The engine lacks the setting; six profiles carry it. |
| Controls | Steering wheel | Present, off until chosen |
| Display | Full screen, internal resolution, picture look, sharp 2D, deinterlacing, overscan | Present in F1 |
| Display | Window size, VSync, waiting pictures | Missing in F1. VSync and queue length have `PS2_PRESENT_MODE` and `PS2_FRAME_LATENCY` only. In work. |
| Display | 16:9 without stretching or black bars | Needs an adapter. F1 has a widescreen switch; the correct camera comes from the game. |
| Display | 50 or 60 pictures a second | `--pal` and `--ntsc` exist. A correct choice needs an adapter, because the game's own time step has to follow. |
| Display | More pictures than the game draws | Needs an adapter, [Milestone 7](../ROADMAP.md#milestone-7--investigate-high-refresh-without-changing-game-speed) |
| Performance | Quality that falls under load and recovers | It can fall once and does not come back |
| Performance | Vector programs prepared before play, for every disc edition | Missing in the engine |
| Performance | Direct3D 12 shaders kept on disk | Missing in the engine |
| Sound | Volume, mute, mute in the background, device, slow-motion sound | Present in F1 |
| Sound | Starts without a sound driver, at the right speed | Present, tested without a game |
| Sound | Sound returns after the device was lost | Missing in the engine |
| Saves | Memory cards with staged writes and backups, quick saves | Present |
| Saves | A second start cannot take the card away | Missing: the second run plays without a card |
| Diagnostics | Log, crash report, frame timing | Present |
| Diagnostics | One bundle without private data, made on request | Missing |
| Accessibility | Every menu reachable with a controller, readable size | Partly present |
| Accessibility | Contrast, languages, reduced flashing | Missing |
| Setup | Disc check, choice of folder, progress, repair, safe updates, packages for three systems, launcher settings | Not part of the engine. Every game carries its own copy. |

The last row is the largest gap. A new port today copies thousands of lines of setup and packaging from an older one. The roadmap therefore treats a shared setup kit as part of the engine's job.
