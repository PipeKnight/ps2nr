# ps2nr development roadmap

**29 December 2026, updated 30 December · Engineering plan**

## The goal everything is measured by

**When another PS2 game is added, its developer at once has a complete modern PC port, with all the shared settings for graphics, sound, controls, saves, performance, diagnostics and accessibility.**

The [new-game acceptance test](docs/new-game.md) makes this checkable. Someone adds a game with nothing but its disc signature and an almost empty profile. The exported port then has the full set of shared settings and services, and each feature reports itself as working, unavailable with a reason, or needing a game adapter. WRC (2001) and WRC II Extreme, two new ports that still use the older engine, are the first trial cases. These are trial exports, not a switch.

A change earns its place here if it moves that test, helps a weak computer or fixes something players notice. It has to work for games of any kind. Game-specific work should concentrate on what only that game can tell us: which camera is active, how its engine reads a pedal or when a race begins.

| Milestone | What it gives the next new game |
|---|---|
| 0 · Baseline | Proof that a change for one game leaves the others alone, and a fair way to compare speed. Nothing a player sees. |
| 1 · Consolidation | The fixes that now live in 22 separate profiles, without copying any. A short profile file and the capability report. |
| 2 · Quality that recovers | Playable speed on weak computers without choosing settings, and less stutter at the first start |
| 3 · PC experience | The settings a player expects in F1 and `keys.ini`, safe saves, and a setup and start program that no longer has to be copied |
| 4 · Input and feedback | Controllers that feel right at once. The game adds the range of its pedals and, if it can, its telemetry. |
| 5 · Wide picture and HUD | The mathematics and the switch for a true wide picture. The game adds which camera and which HUD. |
| 6 · Debugging tools | Faults of a new game are easier to locate: a single picture replayed, a single function compared |
| 7 · High refresh | Smooth motion for a game whose adapter exposes its camera. Otherwise "needs a game adapter". |

The first three milestones establish a reproducible baseline, share code between WRC 3 and WRC 4 while preserving their differences, and make graphics quality recover after a slowdown. The released games move one group after another, [Auto Modellista and Tourist Trophy first](#when-the-games-move). The milestones describe planned work and acceptance tests; the baseline section describes what was observed in the source.

**Jump to:** [Goal](#the-goal-everything-is-measured-by) · [Progress](#progress) · [When the games move](#when-the-games-move) · [Baseline](#2-establish-what-exists) · [Reuse policy](#3-reuse-policy) · [Architecture](#4-architecture-four-layers-and-a-narrow-family-boundary) · [Milestones](#5-implementation-sequence-and-acceptance-tests) · [Verification](#7-verification-rollback-and-eventual-adoption)

**Existing work:** [Feature audit of all 22 game repositories](docs/game-feature-audit.md) · [Index of the 564 distinct game patches](docs/game-patch-index.md). Check the source, profile gaps and regression cases before implementing a shared feature.

**QA infrastructure starts in Milestone 0.** The [QA plan](docs/qa-plan.md) maps existing `ps2-qa` tools to the work below. Start with replay and performance comparisons, then add fault injection and visual checks. Each tool must detect a known bad case before it can decide whether a change passes.

## Progress

| Milestone | Done in `main` | Next |
|---|---|---|
| 0 | Reproducible exports of all 22 profiles, offline checks of recordings, cards, frame times and cached programs, run manifests and paired comparisons. All tests without a disc run on Windows, Linux and macOS, and inside each of the 22 exported SDKs. | [More tests on GitHub](docs/qa-plan.md#continuous-integration): sanitizers, and pictures without a graphics card. Then compare pictures, chip audio and card operations of real scenes. |
| 1 | Shared by all profiles: start without a sound driver, steady speed without sound, refresh rate and controllers after a quick load, cancelled IOP timers, and saving the memory card in the background. `scripts/profile_trees.py` moves shared code from the games into the engine without changing a game. | The other large groups of identical helpers, then the [audit's list for the common base](docs/game-feature-audit.md#for-the-common-base), then the profile schema with the capability report, then WRC 3 and 4 |
| 2 | Not started | Observe-only GPU timing |
| 3 | Begun. In F1 and `keys.ini`: VSync, less input lag, window size, pictures a second, mix headroom. Full screen without a window manager. A second start is refused, every button is shown inside the menu, and the whole menu works with a controller. | The picture format in a real game, then the setup kit: one shared setup behind the start program |
| 4 to 7 | Not started | |
| 8 | Started. FSR 1 is a picture look and two fields can be joined without double edges, for every game; both are off by default, and their comparison in real games and their times are open. The engine can already load texture packs and write textures out. | Pictures and times of FSR 1, then B and C |

**Order of work.** Tests on GitHub, then Milestone 1. Settings, sound and saves of Milestone 3 come next, before the larger part of Milestone 2, because the pilot games need them. Milestone 8 serves every game and waits for them too, except for pieces that fit in cheaply between.

Five settings come before the rest of Milestone 3, because players asked for them: the installation folder, 16:9 without black bars, VSync with less input lag, resolution and picture rate. The last four belong in F1 and in `keys.ini`. The folder is chosen at the first start.

Two pieces that the games have already worked out belong here, in this order:

1. **Picture format, before Wave 1.** Built, tested without a game so far. One choice of 4:3, 16:9 stretched or wide camera in F1, in `keys.ini` and as a start option, in the form of WRC II Extreme (`picture_format`). It replaces the switch for 16:9. WRC II Extreme moves in Wave 1, and a game moves only when ps2nr has everything its old version had. Its own camera comes with its profile. The choice itself is the same for every game. Where the camera is stays the adapter's part (Milestone 5), and without an adapter the menu offers the first two only. An old `widescreen` line keeps its meaning.
2. **Start program for Windows, as the first large part of the setup kit** (Milestone 3, item 6). Built: disc image and settings ([scripts/StartWindow.cs](scripts/StartWindow.cs)), the folder ([scripts/GameFolder.cs](scripts/GameFolder.cs)), the check of the disc image ([scripts/DiscImage.cs](scripts/DiscImage.cs)) and the program that puts them together ([scripts/StartProgram.cs](scripts/StartProgram.cs)). [docs/start-program.md](docs/start-program.md) is the contract between it, the tools and the game's setup. [scripts/start_program.py](scripts/start_program.py) makes the EXE from the game's profile, and [scripts/desktop.py](scripts/desktop.py) is the shared setup behind it. The same start for Linux and macOS is [scripts/start_unix.py](scripts/start_unix.py), in a tar.gz, an AppImage or an app, and a Linux without build tools gets its own set ([scripts/linux_tools.py](scripts/linux_tools.py)). A game that packs its vector programs is played unseen by a route in its profile, without drawing and without a graphics card. Relocatable modules on the disc and further programs that the profile names are translated as well. Next: a trial of all this with a real game, which needs a real disc. The start window asks for the disc image, the folder and the settings, in the form of Kaido Battle 2 and Rumble Racing, where the accepted file types are a parameter. It lives in a game's package and not in the engine, so no wave waits for it: a game keeps its own window until the shared one is there.

## When the games move

| Wave | Games | Begins when |
|---|---|---|
| First | Auto Modellista and Tourist Trophy | The comparison with their present version on the server is passed: not slower, the same picture, and the conditions below. They do not wait for Milestone 1. |
| 1 · Trial | WRC (2001) and WRC II Extreme. They are unreleased, so no player can be hurt. | Milestone 1 is done |
| 2 · Pilot | WRC 3 and WRC 4 | Wave 1 has worked, and the parts of Milestone 3 that players notice are done: settings in F1 and `keys.ini`, sound and saves |
| 3 · The others | By families: Tokyo Xtreme Racer with Kaido, then TOCA, then the rest | The pilot has been out for one to two weeks without serious complaints |

Four profiles have changed on purpose since they were made: joining two fields (`PS2_FIELD_LINES`, `PS2_FIELD_MOTION`) is now shared code, and with `PS2_FIELD_LINES=1` their window presents through WebGPU. Before one of these games moves, its recorded pictures have to be compared again with its present version, and window pictures as well, because `--frames-dir` holds single fields:

| Game | What changed in its profile | To compare before the move |
|---|---|---|
| Battle Gear 3 | its own copy of the rule gave way to the shared one | recorded race and window pictures with `PS2_FIELD_LINES=1` and `PS2_FIELD_MOTION=2`: running digits, bridge, signs |
| Wangan Midnight | the same | recorded race and window pictures with `PS2_FIELD_MOTION=1`: dashboard and lettering over a moving picture |
| Kaido Battle 2 | the same | recorded race and window pictures with the settings of its released version |
| Enthusia | an older form without the protection of lettering; the shared one has it | recorded race, window pictures, and the whole picture (`PS2_FULL_PICTURE`) with and without the two settings |

Milestones 4 to 7 are not waited for. Games get them later as ordinary updates. Until its wave begins, no game repository is changed for the move.

**Every game has to meet these conditions:**

1. Every fix of its old version is in ps2nr.
2. The same recorded input gives the same pictures, sound and course of the race, or the difference is explained.
3. It is not slower on a weak computer.
4. Saves and settings survive the update from the last published version.
5. The whole CI is green on the exact commit that the game takes.
6. The way back to the old version works.

From the start of the pilot, the old engine only gets important fixes.

## 1. What to carry forward from Re-Amped

[RC Revenge Pro: Re-Amped](https://github.com/BTTFForever/rc-revenge-pro-re-amped/tree/cff67efaceaac4d7ae3f2217f05feeef17edd392) by BTTFForever is a useful reference for the player experience. A player can bind throttle to a trigger, pause without confirming a menu item, see the correct button prompt and return to driving. If the GPU falls behind, the game can reduce quality temporarily without overwriting the player's preference. These are useful end-to-end tests for ps2nr.

The reference has unusually deep knowledge of one game. Its author describes 1,730 decompiled functions, debug information and six specific VU1 programs. Its native Vulkan renderer knows the game's draw sequence. Its controller effects know which surface a car is on. A general runtime sees lower-level operations and cannot infer those facts reliably. The reference's reported latency, racing results, hardware coverage and frame rates are observations about that port. They are not ps2nr benchmarks.

For each pilot, record the features verified, games covered, remaining per-game code, maintenance effort and regressions. One intervention in a physics loop can cost more than an entire settings screen.

| Ownership | Examples | Evidence needed before enabling |
|---|---|---|
| Shared host | Settings, screen modes, bindings, audio recovery, frame pacing, diagnostics, backup policy | A host or backend capability test and a safe failure path |
| Shared service plus adapter | Hor+ camera, in-game prompts, entry from a game's pause menu, surface feedback, split-screen layout | Verified game identity, a trustworthy signal or hook, and a fallback |
| Individual game | Physics and AI, draw distance, editor limits, opponent count, engine-specific shaders, semantic motion interpolation | A separate experiment with game-specific state and gameplay tests |

## 2. Establish what exists

### 2.1 Profile duplication

At [the baseline revision](https://github.com/PipeKnight/ps2nr/tree/bd1585db576691fe6c361fea8e31d1f155db664b), I split the 22 profiles at file boundaries and compared the full text of each file patch, including hunk headers. The last column counts the largest group of identical patches for a given file. Runtime behavior still needs separate tests.

| Patched file | Profiles touching it | Largest identical group |
|---|---:|---:|
| `host/window.cpp` | 22 | 5 |
| `host/keymap.cpp` | 22 | 2 |
| `runtime/src/gs/gpu/gpu.cpp` | 22 | 2 |
| `runtime/src/iop/sio2.cpp` | 22 | 10 |
| `host/quickmenu.cpp` | 21 | 16 |
| `host/pad_ports.hpp` | 20 | 20 |
| `host/pad_guess.hpp` | 20 | 19 |
| `host/start_hint.hpp` | 19 | 19 |
| `host/frame_clock.hpp`, `host/start_sdl.hpp`, `tests/frame_clock.cpp` (each) | 11 | 11 |

Start with the large groups of identical patches. The first four rows need closer review: every profile touches those files, but most changes are different.

WRC 3 and WRC 4 share **61 of 65** file patches. The four differences are `host/keymap.cpp`, `host/pad_test.cpp`, `runtime/src/gs/gpu/gs.wgsl` and `tests/wrc_road.cpp`. Escape sends Start and Triangle in WRC 3; WRC 4 needs Start alone. A binding can become a parameter. A shader difference needs its own visual evidence.

### 2.2 Build on these systems

| Existing entry point | Next change |
|---|---|
| `scripts/export_backend.py`, `.github/workflows/ci.yml` | Keep deterministic SDK generation, commit pins, SHA-256 verification, achievement identity and all-profile exports. Add a resolved capability manifest, origin inventory and per-file comparison. |
| `host/quickmenu.cpp`, `host/keymap.cpp`, `host/window.cpp`, `host/wheel_force.hpp` | Separate persistent preferences, device capabilities and per-player input contexts. Keep SDL2 working while evaluating any SDL3 requirement. |
| `host/auto_scale.hpp`, `host/window.cpp`, `runtime/src/gs/gpu/gpu.cpp` | The base host can lower 2× once. GPU timestamps are optional. Add a measured, reversible controller with a conservative fallback. |
| `host/sound_out.hpp`, `runtime/src/iop/sio2.cpp`, `runtime/src/quick_keys.inc` | Extend existing audio, card backups, recovery, quick states and input recording. Test failure handling before altering formats. |
| `scripts/replay.py`, `scripts/test_vu0_codegen.py`, `scripts/test_vu_codegen.py`, `tests/hwalpha.cpp` | Reuse input replay, interpreter comparisons and renderer differential tests as reference paths. |
| `PS2_GPU_BENCH` in `gpu.cpp`, `scripts/hwdiff.py`, `tests/present_capture*` | Existing in-process frame replay and picture comparison reduce the work. The new deliverable is a portable, versioned capture that a separate build can replay. |

## 3. Reuse policy

Keep the reusable core under MIT. Use Re-Amped as a reference for behavior, architecture and test cases. Its [porting guide](https://github.com/BTTFForever/rc-revenge-pro-re-amped/blob/cff67efaceaac4d7ae3f2217f05feeef17edd392/docs/PORTING_FROM_THIS_PROJECT.md) distinguishes the project's GPL-3.0 code from separately licensed dependencies.

1. Check the exact revision, file headers, nested dependencies and local changes before adopting any component. Record the source, authors, license, modifications and required notices.
2. Use independently written implementations or material with verified compatible permissions. For a useful GPL component, ask the relevant rights holders whether they can also offer it under MIT. A request alone grants no permission.
3. Keep copyright and license texts with the code and in the applicable packages. Credit upstream work in the README. Check source archives, embedded SDKs and binary distributions separately.
4. Evaluate the benefit and maintenance cost of a specific implementation before considering a license change. Keep game data and generated game code out of the repository.

## 4. Architecture: four layers and a narrow family boundary

1. **Core.** Keep EE translation, VU execution, memory, IOP, SIO2, GS, SPU2, timing, system calls and disc access independent of the racing genre. Own deterministic state and safe synchronization points here. No hardware UI dependency in the core.
2. **PC services.** Provide presentation, graphics policy, SDL devices, settings, overlay, accessibility, saves, achievements integration, diagnostics, performance measurements and launcher contracts. Keep policy separate from backend operations.
3. **Optional racing services.** Consume validated telemetry for pedals, steering, wheel forces, feedback, instruments, cameras, lap timing and experiments in presentation. These services must compile out or remain idle for unrelated games.
4. **Game adapters.** Own executable signatures, regional layouts, probes, context and camera detection, game-specific rendering repairs and any approved guest modifications. A family library may sit here when at least two adapters demonstrate the same semantics.

**Data flow:** Read guest state at a defined emulation boundary. Publish an immutable, versioned snapshot with a simulation tick, player ID, units, validity flags and generation number. Render, overlay and device code consume snapshots without retaining guest pointers. Apply configuration changes on the owning thread. Invalidate stale samples on reset, save load, device reassignment and game changes. Keep effects read-only unless a separately reviewed hook explicitly permits a write.

**Profile resolution:** Resolve versioned defaults → optional genre → one reviewed family → title → exact edition. Keep user preferences separate. A feature is active only when compiled support, backend/device support, verified adapter capabilities and user policy agree. Reject unknown fields, cycles, incompatible overrides and ambiguous signatures. Print the resolved value and its origin in diagnostics. An unknown edition disables unsafe hooks; reject unsupported discs when even the base launch is unsafe.

Use a small validated TOML schema, or an equivalent format already supported by the build tools. Generate stable C++ descriptors at export time. An illustrative declaration:

```toml
schema = 1
game = "wrc-4"
family = "wrc"

[input]
escape_actions = ["start"]

[camera]
provider = "wrc"
requires_verified_edition = true

[presentation]
interpolation = "off"
```

The declaration requests a provider. It cannot certify that a camera, RPM value or device is available. Preserve existing `.diff` support for genuinely unique changes during the transition. Fail on overlapping patch ownership and avoid a new hierarchy of hand-edited full-file patches.

## 5. Implementation sequence and acceptance tests

### Milestone 0 — Establish a trustworthy baseline

1. Record public and candidate revisions separately. Inventory each of the 22 exported profiles by file contents, modes, patch origins, build options, supported editions, dependencies, licenses and configuration versions. Use only independently verified inputs.
2. Establish reproducibility: export twice at the same commit from clean independent directories and compare archive hashes. Across commits compare normalized paths, file hashes, modes and generated metadata separately. The archive prefix and `PIPEKNIGHT` record contain the revision, so a new commit can change the ZIP hash even when behavior is identical.
3. Define a replay record: executable and SDK hashes, disc identity, state version, isolated card, RTC, region, actual input samples, renderer, driver, worker mode, cache state and seed. Separate cold preparation from measured runs. Reject unexpected compiler activity during a warm measurement.
4. Run each baseline against itself first. Capture raw frame hashes, chip PCM, sample counts, guest cycles, card reads/writes and contents, and selected memory checkpoints. Keep stretched device audio separate. For threaded runs log the input consumed by the guest and presentation sequence numbers.
5. Measure performance separately on the same machine and power state. Report median and p95/p99 frame times, missed deadlines, GPU busy time, CPU time, queue depth, audio underruns, peak memory and first-playable time. Record at least three comparable warm runs and the variance.
6. **[QA infrastructure](docs/qa-plan.md#1-milestone-0--comparable-runs).** Extend `scripts/hitches.py` and `scripts/replay.py` with shared offline readers for frame, picture, audio, input and compiler records. Reject mismatched runs, truncated input and unconfirmed options. Report the first divergent pad sample, checkpoint or card write, and check VU interpreter use during warm play.
7. **[Continuous integration](docs/qa-plan.md#continuous-integration).** Run on GitHub whatever needs no game: Windows, Linux and macOS, the exported SDKs, sanitizers, fuzzing and pictures drawn without a graphics card. Real games and speed measurements stay on private machines.
8. Separate normal-speed measurements, diagnostic traces and image capture. Hitch logging can disable asynchronous GPU submission. Log the actual submission mode and retain nearby pictures when matching window and emulation threads.

**Exit:** All profiles resolve or have a recorded blocker. Identical control runs are reproducible before they are used for pass/fail comparisons. A known mismatch stays visible. A change to timing, visuals or audio requires a documented expectation and a separate control.

### Milestone 1 — Consolidate without changing play

1. Start with common pad-slot selection, device guessing, startup hints and clock helpers. Compare each exported file and preserve exceptions. Extract reusable behavior from `quickmenu.cpp` before attempting `window.cpp`, `sio2.cpp` or `gpu.cpp`.
2. Introduce the schema and capability report. Run the old and new profile paths side by side in tests. Require a reviewed reason for every output difference. Preserve existing keys, CLI and environment overrides, save paths, state compatibility, controller databases and achievement IDs.
3. Pilot WRC 3 and WRC 4. Extract shared camera math and verified road handling. Keep Escape mappings, shader choices and their expected results explicit. Test pause, resume, menu navigation, road seams, headlights, depth and HUD anchors.
4. Use Enthusia's `--driving` probe as an independent test of the context interface. Use Bomberman Kart’s battle modes as a control for four ports, multitap and reconnect. Use Auto Modellista to test a separate graphics menu, its 1×–4× limit and existing shortcut assignments.
5. Investigate Rally Evolved, TOCA 2/3, TXR Zero/3, Drift/Drift 2/Kaido and the Tourist Trophy/Gran Turismo family separately. Shared branding is only a hypothesis. Require matching structures and behavior across editions before sharing hooks.
6. Run the [disc-free regression cases](docs/qa-plan.md#2-milestones-1-to-4--regressions-without-game-data) against the exported profiles. Start with four-port replay, old TOCA state layouts, WRC tile bounds, FXC warmup and the tutorial entry check. Keep game-specific expectations in fixtures.

**Exit:** All 22 SDKs export reproducibly. An almost empty profile passes steps 1 to 4 and 7 of the [new-game test](docs/new-game.md#the-test). The pilots preserve expected pad packets, images, PCM, cycles, cards and menu behavior. Unknown editions and missing providers fail safely. A family fix has one implementation and distinct per-game tests.

### Milestone 2 — Make graphics quality recover automatically

1. Extend `AutoScale` with an **observe-only** mode. Collect GPU timing asynchronously where supported. Separate GPU cost from CPU emulation, shader compilation, uploads, loading, audio throttling and time waiting for presentation. Mark missing or stale samples. Avoid synchronous GPU readback in the hot path.
2. Track requested, supported and effective quality separately. Start with a reversible 2× ↔ 1× prototype. Add 3×, 4×, 6× and 8× only where supported, bounded by the user's ceiling, profile, allocation limits and peak memory while switching. Preserve fixed scale as a reliable opt-out.
3. Use sustained pressure to lower one step, longer stable headroom to attempt recovery, and a cooldown with increasing delay after failed upgrades. Ignore pause, loading, resize and device loss. Without reliable GPU attribution, keep the conservative path and record why. Treat audio starvation as a separate signal.
4. Prepare resources off the active path where safe, commit at a frame boundary and retain the working set on failure. Protect pipeline caches and respect current FXC warmup limits. Test allocation, bind, shader and device-loss failures at every supported transition.
5. Evaluate FXAA, supersampling, sharpening, anisotropic and nearest/bilinear filtering independently. Separate world textures from HUD/text only when classification is reliable. Let the player choose whether resolution or anti-aliasing gives way first. Avoid importing the reference port's quality ladder unchanged.
6. Exercise WebGPU through Vulkan, D3D12 and Metal as available. Test adapter selection on hybrid systems, cached and corrupt pipelines, fallback startup and presentation without unnecessary CPU copies. Keep a working software diagnostic path. Test worker counts and split-screen load before tuning concurrency.
7. **[GPU Guard transfer trial](docs/qa-plan.md#3-milestone-2--gpu-guard).** Compare a GPU-only 2× → 1× transfer with the current CPU round trip, initially on Intel Direct3D 12. Hold the decision time fixed, compare all 4 MiB of guest VRAM and subsequent pictures, then measure the stall and audio separately. Keep the CPU fallback until each device path earns support.

**Exit:** A sustained GPU overload causes a controlled reduction; stable headroom restores quality without exceeding the request. CPU-only slowdown, a single stall and a pause cause no inappropriate step. An oscillating trace cannot thrash resources. Failed upgrades retain a valid picture. Preferences on disk never change. Verify with synthetic traces and hardware, and report any backend with missing evidence.

### Milestone 3 — Deliver a consistent PC experience

1. **Settings and overlay.** The picture format comes first: 4:3, 16:9 stretched and, with an adapter, the wide camera. Test every value in F1, after a restart, as a start option that locks the line, and with an old `widescreen` line. Build a shared, controller-accessible menu with keyboard and mouse navigation, focus recovery, scalable text, contrast, localization, themes and per-game shortcut overrides. Keep an escape route after invalid rebinding. "Skip the intro films", a player's wish, has its line in `keys.ini`, F1 and the start window; it appears once a game's adapter knows how to skip them safely ([ps2/intro_game.hpp](runtime/include/ps2/intro_game.hpp)). Label options as live, restart-required or unavailable, with the reason. Add a timer to revert unusable display changes. A game's own menu can later open the same screen and return focus correctly.
2. **Window and display.** Offer monitor selection, automatic and explicit resolutions, windowed, borderless and supported exclusive modes. Handle DPI, resize, monitor removal, minimize/restore, cursor hiding, sleep inhibition and exit confirmation. Track pause reasons so restoring focus never resumes a game paused for another reason. *Done: the pointer is hidden over the game, and the screen stays awake except while the window is minimized or the menu is left alone for five minutes (`host/screen_awake.hpp`, `tests/pointer_and_sleep.py`).*
3. **Pacing and VRR.** Separate guest fields, simulation steps, rendered pictures and actual presents in the UI and logs. Preserve each edition's timing, including 50 Hz and fractional NTSC where applicable. Test sync modes, focus changes and refresh rates from 60 through 240 Hz. A 162 FPS limit on a 165 Hz screen is an optional experiment when appropriate; it neither proves VRR engagement nor produces 162 distinct game states.
   - **VSync has a third choice, "strict", from [TOCA 3, issue 29](https://github.com/PipeKnight/toca-race-driver-3/issues/29).** "On" takes Mailbox where the system offers it; "strict" is always Fifo, where every picture waits its turn. It appears only where the two differ. Auto Modellista's own graphics page already uses Fifo for "on". Open: whether it ends the tearing that the player saw, which needs that PC. Also open: without a choice by the player, a system without Mailbox takes Immediate, which can tear. Fifo would not, but it ties the game's speed to a slower screen, so measure it on a Mac first.
   - **One hint for each game names a smaller resolution.** It appears when the graphics card keeps the game below full speed for ten seconds, or when the picture has more lines than the window and a smaller step would still fill it. Loading, pauses and compiling do not count, and neither does a slow processor. It changes nothing by itself, and `resolution_hint = off` in `keys.ini` remembers it. A resolution set from outside (`PS2_SCALE`) gets only the first kind.
4. **Audio.** Offer device choice, default-device changes, normal and low-latency buffers, gain, mute in background and controlled time stretching. Handle unplug, missing drivers, recovery and joined worker shutdown. Keep video and controllers usable without audio. Preserve guest channel modes where available. Separate engine, music and effects controls require access to individual streams. Measure latency and underruns locally; do not adopt Re-Amped's figures as targets.
5. **Storage.** Extend card backups and recovery with single-writer protection, safe same-directory replacement, explicit flush and recovery tests on each OS. Keep settings, game saves, quick states and enhancements separate. Test disk-full, abrupt exit, partial writes, damaged states, concurrent writers, upgrade and rollback. Validate card slot count and edition compatibility before import. Keep PC-only values out of the PS2 save format.
6. **Setup, launcher and diagnostics.** Every port carries its own copy of the setup today, so each fault has to be fixed many times. Build one kit from the [faults already solved in the games](docs/game-feature-audit.md#for-a-shared-setup-and-start-program): choice of the folder, progress in every long step, repair after an interruption, a refused second start, nothing left running, and packages for three systems. Define a common library or CLI contract first. [scripts/patience.py](scripts/patience.py) is the first piece of the kit; [scripts/setup_kit.py](scripts/setup_kit.py) and [scripts/together.py](scripts/together.py) are the base of the shared setup, [scripts/desktop.py](scripts/desktop.py), which takes a game from its disc image to the finished program with nothing but a profile. [What a new game still has to bring](docs/new-game.md#the-test) shows how far that goes. The start window for Windows is the second: one source file that CI compiles and operates, with the title, the accepted file types and the settings as parameters. It takes the list of settings from the engine, so that it can never offer one that a game does not have, and keeps them in `keys.ini`, where F1 has them too. It works with the keyboard alone. The third is the choice of the folder, which also finds it again and moves it. The package's start program that puts them together is the next one. Validate supported ISO/BIN/CUE layouts, region, boot executable, truncation and actual CPU/GPU requirements. Preserve original media during conversion. Test Unicode paths, remembered and switched discs, command-line launch, progress, reuse, shortcuts, local icon handling and actionable errors. Keep the last two logs and an opt-in redacted diagnostic bundle. Never upload captures automatically.

**Exit:** Steps 5 and 6 of the [new-game test](docs/new-game.md#the-test) pass. A player can complete setup, change settings, recover from a display mistake, lose and regain a controller or sound device, save, update and reload without editing files. Test the packaged entry point. Reject any path that silently replaces a valid save or activates an unsupported feature.

### Milestone 4 — Share input, racing feedback and prompts

1. **Per-player input.** Keep classic controls available. Offer optional analog racing triggers with face buttons intact. Convert pressure in the common PS2 pad backend. Test partial, full, release and simultaneous digital input through SIO2. Preserve game-specific curves, start boosts and simultaneous pedal behavior. Never impose trigger subtraction across all games.
2. **Bindings and contexts.** Support sticks, triggers, keyboard sharing, multiple controllers, per-player dead zones, calibration, sensitivity, conflict resolution and reset. Separate host UI navigation from guest gameplay. Model menu, driving, pause, replay, loading, cutscene and unknown. On a context switch suppress held actions until released. When guest context is unknown, retain the safe existing mapping.
3. **Prompts.** Resolve actions after remapping for each player. Support original, match-device and hidden prompts. Filter stick noise before changing device identity. Implement host glyphs first using authorized artwork. In-game replacements require verified action mapping, atlas regions, language, viewport and cache invalidation. The current texture-pack path is inactive on `PS2_GPU_HW=1`; provide a tested alternative or keep the original prompt.
4. **Telemetry.** Begin with speed, RPM, throttle, brake, gear and pause state. Add wheel slip, suspension travel, speed limits, surface, impacts, airborne and boost only when validated. Distinguish missing data from zero. Test units, ranges, stale readings, replay, loss of focus and per-player ownership.
5. **Effects.** Keep original rumble and wheel feedback. Add independently adjustable menu haptics, trigger resistance, ABS, gear shifts, surface effects and light cues for vehicle color, countdowns, impacts and laps. Cap output, offer reduced flashing, release resistance when unused, and restore neutral output on every exit path. Treat Xbox impulse triggers and Steam Controller audio haptics as hardware experiments. Defer SDL3 migration until a measured compatibility gap justifies it.
6. **Optional consumers.** Feed instruments, lap displays or an opt-in local SimHub bridge from the same read-only telemetry. Require separate user consent and safety limits before any motion-platform output.

**Exit:** Holding throttle while pausing cannot activate a menu item. Unplugging and reconnecting a pad cannot switch players or leave an effect active. Virtual-device tests cover routing and actual stop commands. Real controllers and wheels must confirm physical behavior before a device is listed as supported.

### Milestone 5 — Widescreen, HUD and multiplayer

1. Provide shared aspect, pixel-aspect, viewport, projection, safe-area and anchor calculations. Test 4:3, 16:9, 16:10, 21:9 and 32:9, including live resize and PAL/NTSC differences. Keep original geometry and overscan controls selectable.
2. Let the adapter identify gameplay cameras, projection updates, culling, mirrors, FMV, menus and editor views. Expand horizontal field of view only when the camera and visibility logic support it. Preserve video aspect and permit separate HUD and menu scaling. Avoid globally stretching sprites.
3. Calculate each split-screen viewport separately. Validate both orientations where supported, per-player maps, rain, shared countdowns, prompts and feedback. Adding players or opponents requires a separate game investigation into AI, memory, serialization and performance.
4. Reproduce the same race across aspect ratios. Compare AI positions, collisions, wheel contacts, RNG, lap times and finishing order at identical simulation ticks. Identify cases where wider visibility changes physics. Keep a behavior-changing correction optional and separately documented.

**Exit:** Expanded views reveal additional scene content with correct proportions. No missing geometry, displaced HUD, broken video or unapproved simulation change. Fall back to the original viewport when a camera signature fails.

### Milestone 6 — Build two independent debugging tools

**A. Portable graphics replay**

1. Extend the existing benchmark with a versioned capture of initial GS state, relevant VRAM pages, ordered transfers, draw commands, synchronization, display state and referenced resource data. Begin with a single self-contained frame. Add a preceding frame sequence for feedback and temporal effects.
2. Replay offline in a fresh process. Separate guest-level captures for cross-renderer comparisons from backend-specific captures for performance work. Reject malformed lengths, unsupported versions, missing pages and inconsistent resources.
3. Compare output, intermediate surfaces and the first differing draw. Pilot WRC headlights and roads, Auto Modellista HUD strips and an upload-heavy TOCA scene. Use exact comparisons for unchanged paths and reviewed masks or tolerances for intentionally different rendering.
4. Add [temporal image checks](docs/qa-plan.md#4-milestones-5-to-7--visual-regressions) for single-picture flashes, moving foliage, road seams, missing HUD elements, repeated images and blackouts. Use deliberate scene cuts, moving signs and static menus as controls.
5. Keep raw captures private because they may contain game textures or memory. Publish synthetic minimal reproductions where possible.

**B. Function comparison and incremental native replacements**

1. Profile translated functions by inclusive time, exclusive time, frequency and stalls. Pick one expensive, deterministic leaf with bounded memory access. Support stripped binaries through validated edition signatures; debug symbols are optional.
2. Run the current translation as the reference and an independent replacement on isolated inputs. Compare return state, live registers, flags, touched memory, exceptions, guest time and side effects. Prevent duplicate audio, DMA, file, card or device operations. Exclude unsafe functions until those effects can be isolated.
3. Save the first mismatch privately and minimize it. Test thousands of representative calls, rare branches, boundary values and every supported edition. Validate against an independent interpreter or other trusted evidence where available: two equivalent implementations can share a bug.
4. Enable only after a measurable end-to-end win, an explicit allowlist and an immediate fallback. Record the original function identity and invalidate stale approvals on an executable change.

**Exit:** A deliberately corrupted draw and an incorrect replacement are both detected and localized. A disabled replacement follows the reference path exactly. No full-game decompilation is required.

### Milestone 7 — Investigate high refresh without changing game speed

1. Inventory the actual clocks: VBlank, physics, AI, input, sound, animations, race timers and presentation. Do not impose the reference game's 20 ms physics step or US timing on PAL titles. Preserve existing guest scheduling.
2. Select a verified camera and one vehicle. Retain previous/current snapshots and interpolate presentation-only transforms, using stable orientation interpolation. Measure the additional latency. Reset on camera cuts, teleports, loading, quick loads, replay seeks and discontinuities. Never feed an interpolated transform back into simulation.
3. Expand to wheels, secondary animation, particles, projectiles, textures, HUD, replays and split-screen only after the pilot passes. Check engine pitch, fades, controller effects and random-number consumption. Isolate visual randomness when a game-specific investigation supports it.
4. Compare original cadence with 60, 90, 120, 144, 165 and 240 Hz presentation where the device supports them. Run the aspect-ratio matrix at fixed simulation ticks. Count distinct pictures, repeated presents, input latency, audio drift, physics checksums and race results. Provide an immediate smooth-motion toggle.

**Exit:** The pilot produces genuinely new intermediate pictures, preserves game speed and deterministic gameplay, and meets a measured latency budget. If the adapter cannot expose reliable render state, offer improved pacing only. A 240 Hz swapchain is insufficient evidence of 240 FPS gameplay.

### Milestone 8 — Sharper pictures on weak and strong computers

A weak computer should look better at 1×, a strong one should have something to do with its card. Three features serve both, for every game. The idea and many of the traps below come from [ADHD-TISM's WRC-Recomp](https://github.com/ADHD-TISM/WRC-Recomp/tree/d5f953ac8a4f), MIT licence, which has all three for its own game.

**Conditions for every step**

- Off by default, or chosen to suit the computer after a measurement on it. A weak computer never gets slower without its player choosing that.
- With the feature off, pictures, sound, console cycles and frame times are the same as before. Pictures are compared byte by byte, frame times in alternating runs.
- The label in F1 says what the choice costs and, when it is unavailable, why.
- The project ships no packs, no written-out textures and no enlarged films: they are game art. Everything made from a disc stays on the player's computer. Tests in public CI use pictures drawn for the test.
- From WRC-Recomp its texture pack, its film code and its tools may be used, with credit and its licence text. Its models of the console's chips serve as findings only, because their origin is unclear.

**A. FSR 1 as a picture look**

1. Write the enlargement (EASU) and the sharpening (RCAS) in WGSL from [AMD's own MIT source](https://github.com/GPUOpen-Effects/FidelityFX-FSR/tree/a21ffb8f6c13233ba336352bdff293894c706575), with its copyright and licence text. Compare it with AMD's code compiled for the processor on the same test pictures. *Done on the software driver: of 8.1 million pixels at six sizes a few thousand differ by one step (`fsr1.wgsl`, `ps2fsrtest`). Open: a real card.*
2. Make it one more picture look, with the strength of the sharpening as a choice. Keep it apart from `blit.wgsl`, which seven profiles change. Enlarge across and down by different factors, because the pixels of a PS2 picture are not square. A picture that is already larger than the window keeps the present averaging. *Written: `look = fsr1` and `fsr_sharpening` in `keys.ini`, both in F1.*
3. Compare it with the present Sharp look at 1×, 2× and 3× on 1080p, 1440p and 4K, in a race, on text and on dithered 16-bit colours. AMD designed FSR 1 for smooth input and up to 2× each way; a PS2 picture at 1× is neither. Where Sharp looks better, say so in F1 and keep it as the default.
4. Measure the time on the graphics card, an integrated one included, and the whole game on two slow cores.

*Exit:* the WGSL agrees with AMD's code within one step of 8-bit colour, on the software driver in CI and on one real card. The switch works during play. Costs are written down for one weak and one strong card, or marked as not measured.

**B. Films and field pictures at their full height**

1. Three mechanisms answer the same question today, namely where the display finds all lines of a picture: Enthusia's `PS2_FULL_PICTURE` keeps the whole picture that the game shrinks into a field, `field_motion.hpp` in four profiles joins two fields and leaves out what moves, and WRC-Recomp joins the fields of a film before the game stretches them. Put one interface in front: for each picture the display asks for the best source, and gets the whole picture, two joined fields, or the picture as it is.
2. Move the first two behind it, without a change to the games that use them. *Started: `PS2_FIELD_MOTION` serves every game and runs on the graphics card; `ps2fieldwindowtest` compares its window pictures with the rule on the processor. The common interface is open.*
3. Add films. First find out with `scripts/film_survey.py` which of the 22 games store their films as fields. Join each picture with the neighbour whose lines fit better, find out from the lines which kind of picture holds the upper ones, and take moving pieces from one picture. Handle films that repeat pictures, at 10, 24, 25, 30, 50 and 60 a second. Recognise a film by what the game does with the video chip's output, never by the game's name.
4. Keep the sound together with the picture, and state any added delay. Damaged film data must leave a picture, not stop the game.

*Exit:* a synthetic film with known full-height pictures comes back with the right lines for both field orders and all listed rates. A cut, a black passage and a moving bar show no comb. One real film of a game with fields and one with whole pictures are compared by eye and by numbers. The cost is measured on two slow cores. One mechanism remains.

**C. HD textures, made on the player's computer**

The engine can already write out drawn textures, read replacements with a memory limit and spread the decoding over several frames. What is missing is proof in the 22 games, a way to enlarge without extra tools, and a setting that explains itself.

1. **Measure what is there.** For each profile: does a painted replacement show on road, car, HUD and transparent parts, does the key stay the same from run to run, and what happens with changed palettes, textures replaced in part, mipmaps and textures that the game draws itself? Write down which paths ignore replacements today: the software renderer and `PS2_GPU_HW=1`.
2. **A stable key.** Name a texture by its picture, palette and changed parts included, with a version number for the rule. Reading, decoding and preparing leaves the drawing thread. The original is drawn until the large one is ready. The memory limit follows the card.
3. **Collect.** Write out the textures that appear in the scenes which the setup plays anyway. Collect later ones during play, with a limit on work for each picture and on disk space.
4. **Enlarge.** Offer it in the setup and in F1, off by default. Enlarge a few textures first, and name the time and the disk space for the rest before starting. Work in the setup, while the game is not being played, or at the next start, never during active play. When the engine cannot tell what the game is doing, it waits for the next start. Interrupted work continues where it stopped. Deleting the cache is safe.
5. **Keep the art intact.** Enlarge with the opposite edge as border only in directions where the texture really repeats. Give transparent pixels their neighbours' colour first, and enlarge transparency apart from colour without new values. Put the original's fine grain back. Faces, lettering, logos and HUD get a plain enlargement, because a model invents details.
6. **The tool.** Look first at [Real-ESRGAN-ncnn-vulkan](https://github.com/xinntao/Real-ESRGAN-ncnn-vulkan) (MIT) with the models of [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) (BSD-3-Clause). The licence of the model files is not stated apart from the project's; settle it before shipping or downloading them. The last builds date from April 2022, so test them on current drivers and on Apple Silicon. Fix the file by its hash. Without Vulkan, or when the tool fails, the plain enlargement remains.
7. **Later, for single games:** read textures straight from the files on the disc. That would be complete at once, but needs each game's own format.

*Exit:* a new installation makes its textures without any tool from the player, survives being stopped at every step, and starts again without a cache. Tiles have no seams, transparent edges no fringe, HUD and lettering keep their shapes. A race with enlarged textures has no more late pictures than without them on the computers where the setup recommends it. For comparison: WRC-Recomp measured 1,350 textures in about four minutes and 858 MB with a Radeon RX 7900 XTX; weak cards have no figure yet.

**D. Research after FSR 1: FSR 2 or 3, and DLSS**

No work now. All of them need motion vectors, depth, a picture without HUD and a camera that shifts by parts of a pixel. PS2 games give none of these directly. WRC-Recomp's [finding](https://github.com/ADHD-TISM/WRC-Recomp/blob/d5f953ac8a4f/wrcrecomp/docs/motion-vectors.md) lists three routes: from the camera alone, with one matrix for each object, or by running each vector program twice. It shares the camera data with Milestone 7. DLSS also needs an NVIDIA card, a way into it from wgpu, and [NVIDIA's licence](https://github.com/NVIDIA/DLSS/blob/main/LICENSE.txt), which allows distribution only inside an application and under conditions. Someone has to read those against a public MIT project first.

**Order:** A, then B, then C. A is the smallest and helps weak computers most. The first step of C needs no new feature and can run at any time. The rows in F1 follow the common settings of Milestone 3.

## 6. Keep individual game changes out of the foundation backlog

| Feature | Backend support worth building | Decision reserved for each game |
|---|---|---|
| Native renderer, subpixel precision, shadows and reflections | Capture, timing, texture decoding, cache and transfer measurements, optional specialized path with fallback | VU microprogram semantics, lighting, draw order, geometry corrections and native replacement |
| Fast boot and loading | State-aware request, timeout and ordinary boot fallback | Safe intro skips, required initialization, legal screens, direct-to-race entry and music timing |
| In-game settings | Reusable overlay, theme, localization, focus and return contract | Menu hook, font rights, layout, pause semantics and exit confirmation |
| Track editor, opponent limits, debug menus and cheats | Bounds checks, safe writes, optional settings, achievement restrictions | Grid and layer changes, case-collision handling, memory limits, progression and reversible unlocks |
| Speed, AI and visibility | Deterministic state comparison and event traces | Physics outside the camera, AI frequency, RNG ownership, collision rules and balancing |

Online multiplayer, cloud saves, platform-specific achievements, HDR, Reflex, photo mode and a general mod platform need separate proposals. HD textures are made on the player's computer (Milestone 8); distributing them is not planned. The reference's omissions do not define ps2nr's gaps. Preserve existing wheel support, RetroAchievements, texture replacements and macOS support where available.

## 7. Verification, rollback and eventual adoption

1. **Every change:** keep licensing, refactoring, behavioral changes and performance changes independently reversible. A profile change should show a resolved before/after diff. A shared change should list all affected profiles.
2. **Public CI:** run synthetic tests, profile validation, deterministic exports, package inspection and negative tests with no disc data. Cover Windows x64, Linux x64 and macOS arm64; preserve supported web builds. Report queued or unassigned workers separately from test failures. The [rules for a red `main` and for commits that a game may take](CONTRIBUTING.md) are in CONTRIBUTING.
3. **Private QA:** use licensed local inputs, fixed RTC, isolated state and card copies. Never publish raw state, translated source, captures, signing material or player logs.
4. **Controls:** compare release against itself, candidate against itself, then release against candidate. Windowed synchronous tests need `PS2_ONE_THREAD=1`; `PS2_THREADS=0` alone does not force that path. Test production threading separately. Diagnose the first divergent input, guest event, draw or PCM sample before changing tolerances.
5. **Compatibility cases:** include fractional NTSC timing and HUD integrity in Auto Modellista, old PAL saves and tutorial entry in TOCA, controller continuity in Bomberman, analog pressure in Enthusia, and device shutdown in R: Racing. Recheck cold setup, warm reuse, missing audio, failed video, damaged saves and cache rollback.
6. **Hardware evidence:** record adapter, driver, OS, refresh mode and actual renderer. Test NVIDIA, AMD, Intel and Apple hardware where available. Software rendering validates logic but cannot certify hardware timings, VRR, physical haptics or thermal behavior. Validate Android lifecycle, sustained performance and temperature separately if that target is reopened.
7. **When a [wave](#when-the-games-move) begins:** inventory the then-current game heads and packaging methods again. Export candidate SDKs, run nonpublishing builds, inspect every package, compare same-input play, then update each passing game's exact revision and SHA-256 separately. A failure leaves its existing pin intact. Keep the previous compatible SDK and configuration rollback path.

### First deliverables

- **01 — Rights and artifacts:** component inventory, notice checklist and independent package inspection.
- **02 — Baseline and QA:** 22-profile report, per-file hashes, reproducibility checks, replay schema, first same-build controls and [negative tests](docs/qa-plan.md#5-delivery-and-evidence) for the comparison tools.
- **03 — Family pilot:** WRC 3/4 common implementation, explicit four-file differences, Enthusia context fixture and Bomberman control.
- **04 — First visible improvement:** observe-only GPU timing report followed by a reversible 1×/2× trial and failure-injection results.

Review these results before enabling new defaults across more profiles. Record failed cases alongside successful ones.

## 8. References

- BTTFForever, RC Revenge Pro: Re-Amped [v0.5.1](https://github.com/BTTFForever/rc-revenge-pro-re-amped/releases/tag/v0.5.1), commit `cff67efaceaac4d7ae3f2217f05feeef17edd392`: [README](https://github.com/BTTFForever/rc-revenge-pro-re-amped/blob/cff67efaceaac4d7ae3f2217f05feeef17edd392/README.md), [license](https://github.com/BTTFForever/rc-revenge-pro-re-amped/blob/cff67efaceaac4d7ae3f2217f05feeef17edd392/LICENSE), [porting guide](https://github.com/BTTFForever/rc-revenge-pro-re-amped/blob/cff67efaceaac4d7ae3f2217f05feeef17edd392/docs/PORTING_FROM_THIS_PROJECT.md), [reuse audit §§5, 7, 15](https://github.com/BTTFForever/rc-revenge-pro-re-amped/blob/cff67efaceaac4d7ae3f2217f05feeef17edd392/PORTING_REUSE_AUDIT.md), [pacing](https://github.com/BTTFForever/rc-revenge-pro-re-amped/blob/cff67efaceaac4d7ae3f2217f05feeef17edd392/REALTIME_PACING_DESIGN.md), [controller design](https://github.com/BTTFForever/rc-revenge-pro-re-amped/blob/cff67efaceaac4d7ae3f2217f05feeef17edd392/CONTROLLER_FX_DESIGN.md).
- PipeKnight, public ps2nr: [license](https://github.com/PipeKnight/ps2nr/blob/bd1585db576691fe6c361fea8e31d1f155db664b/LICENSE), [build and link rules](https://github.com/PipeKnight/ps2nr/blob/bd1585db576691fe6c361fea8e31d1f155db664b/CMakeLists.txt), [exporter](https://github.com/PipeKnight/ps2nr/blob/bd1585db576691fe6c361fea8e31d1f155db664b/scripts/export_backend.py), [profiles](https://github.com/PipeKnight/ps2nr/tree/bd1585db576691fe6c361fea8e31d1f155db664b/profiles).
