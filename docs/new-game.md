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
vectors = "boot"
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

**Status.** Step 1 works: `python scripts/export_backend.py GAME FULL_COMMIT OUTPUT.zip --profile GAME.toml` exports the engine from such a file, and `scripts/game_profile.py` checks it. Steps 3 and 4 have begun: every export carries its capability report, each line says which test proves it, and a line without a test says why. The runner does not yet look at the computer it runs on, so "with a graphics card" is a condition and no finding. Step 2 works for the disc itself: `ps2run --check-disc IMAGE` answers in one line, with the exit code 0 or 1 for a setup, and a start from the image writes the same sentence into the log. It names the disc and refuses nothing by itself. It compares the names, the version and the length, and does not read the whole image, so a damaged file inside is not found. That an untried edition gets no hooks by address still rests on the code of each game. Step 7 works for the first adapter, the wide camera: `ps2widecameratest` shows memory without a known camera to every game and checks that nothing is written and the picture stays 4:3. Step 5 is not automated yet and follows with the shared settings (Milestone 3). Step 6 has its first half: [tests/whole_setup.py](../tests/whole_setup.py) takes a made-up game from a profile of a few lines to a finished game on three systems, in a folder with spaces, brackets and an umlaut. It closes the setup in the middle of the compiler, goes on, and starts it twice at once. The Windows program in front of it is tested by itself, not yet together with the whole build, and the setup is closed at one place, not at every step. Step 8 has not been run.

**What a new game still has to bring.** This is the distance to the goal. Everything that is not in this table comes from the engine: menu, settings, controllers, sound, memory cards, quick saves, setup and start program. Of the 58 features in the list at the end of this page, 50 work without an adapter, 5 need one and 3 do not exist yet.

| What | How much work | When it is needed |
|---|---|---|
| The profile: name, title, serial numbers, and how the vector programs are found | About ten lines | Always |
| A picture for the program's icon | One file for each system: .ico, .png, .icns | For a package |
| A trial with the original disc, by somebody who plays it | The largest part for most games | Always. No test here can take its place |
| `entries.txt`: code that the translator does not find in the boot program | `scripts/port.sh` collects it while it plays | Often. Without it this code is translated while the game runs, which can stutter |
| A route through the game (`vectors = "drive"` and `[[setup.drive]]`) | The button presses from the start to a race or a fight, as lines of the profile | When the game packs its vector programs. Of the 23 boot programs I looked at, 5 |
| A finder of its own (`vectors = "own"`), and with it a `tools/desktop.py` of its own | Code for this game | When a route does not reach enough |
| Code that the game loads later | Nothing for relocatable modules (SNR2, xff2): the setup takes them from the disc. For programs that the boot program starts, their names: `programs = ["MAIN.ELF"]` in `[setup]`. For parts that are unpacked in memory and replace each other, a route | Some games. What is missing is translated while the game runs |
| Repairs of the engine that only this game needs | `profiles/GAME.diff` | Unknown before the trial. The profiles in ps2nr change between about 360 and 3,500 lines of the engine, and a part of that is adapters |
| Adapters: wide camera, 60 pictures in a game made for 50, trigger travel, skipping the films, more pictures than the game draws | A few lines to some hundred each | Never to play. Each one only switches its own feature on |
| Build tools on macOS | Apple's command line tools, CMake, Ninja and SDL2 have to be there. The setup says how to install them | For a player on a Mac. On Windows and Linux the setup fetches what is missing |
| Work around a release: README, pages in the launchers, build jobs | Each port still has its own | For a release |

Nobody has taken a real game this way yet. So the table says what is known to be missing, and the first trial will add to it.

**Trial games.** WRC (2001) and WRC II Extreme are new ports that still use the older engine. They are the natural cases for step 8: one starts from an ordinary boot program, the other unpacks its program into memory. I use them for trial exports only. Neither game is switched to ps2nr, and the released games stay where they are. Because both are racing games of one series, a game of another kind has to follow before I call the goal reached.

## Vector programs, for every edition

A vector program that nobody prepared is compiled while the player drives, and the picture stutters. It is easy to miss: one of my older ports prepared the European disc only, and players with the American one had about 55 programs compiled on the road. So every `[[disc]]` says how its programs are found, and a new game gets no SDK while one edition says nothing. The games that are already in ps2nr get a warning.

| `vectors` | What the setup does |
|---|---|
| `"boot"` | Starts the runner with `PS2_VU_PREPARE=boot`. It finds the programs in the player's own boot program, without any address. Try this first: the log says how many it found, and warns when there are none. |
| `"drive"` | Plays this edition unseen by the routes in `[[setup.drive]]` and keeps what ran, loaded code too. Scenes it does not reach stay unprepared. A route can name editions of the other kinds too, with `discs`. |
| `"own"` | Finds them its own way, for example in memory after the game has unpacked its code, and hands over a folder with `PS2_VU_PREPARE=FOLDER`. |
| `"none"` | Nothing: the game sends no programs to the vector units. |

On a route nothing is drawn (`PS2_TEST_DRAW_EVERY`): only the programs count, and drawing with the processor takes most of the time. So it needs no graphics card on any system. In Racing Battle 2,000 pictures of a race took 70 seconds instead of 9.5 minutes, with the same inputs, the same number of cycles and the same pictures at all 33 places I compared. That was one game on one computer, without a compiler at work beside it. A game that reads its own picture back can go another way then; `environment = { PS2_TEST_DRAW_EVERY = "0" }` in `[setup]` draws everything.

I compared the finder with my ports' own one on 23 boot programs, and both gave the same answer. Eighteen hold their code unpacked. WRC 3, WRC 4, WRC Rally Evolved and both editions of Tourist Trophy do not, so `"boot"` finds nothing there.

The entry is only a statement. The proof is a drive with the real disc and the finished library folder: `PS2_VU_STRICT=1` counts every vector program the game started before it was compiled, and a run that left one over ends with code 6. Every edition needs its own.

## A slow computer gets as long as it needs

A limit for a whole step of the setup fails on a slow computer every time, and each new try starts from the beginning. So a step ends only when nothing new has come for a long time. Three rules, and [scripts/patience.py](../scripts/patience.py) keeps the first two for a setup that waits with it:

- Everything new counts: a picture, a program, a file, a log line. Never the seconds that passed.
- The seconds really waited are counted, not the clock. On Windows the clock goes on while a laptop sleeps.
- What is finished is kept, so the next try goes on from there.

The engine waits for its own compilers the same way (`tests/slow_compiler.py`).

## The start window on Windows

Most players start the program with a double-click. [scripts/StartWindow.cs](../scripts/StartWindow.cs) asks for the disc image then and offers the settings that the game has. A package builds this one file into its start program, with the C# compiler that every Windows has, and needs to say only its title, its disc, the accepted file types and what is wrong with an image. The head of the file shows the four calls.

- The settings are lines of `keys.ini`, the ones that F1 shows and writes. So the window always shows what was chosen last, here or in F1. Only what the player changes is written, and every other line of the file stays as it is.
- `python scripts/start_settings.py --out FILE` writes the list of settings for the game, from the source of its engine. A game without a camera adapter does not offer the wide camera. A new setting belongs in [scripts/start_settings.toml](../scripts/start_settings.toml) once, and every game has it.
- A setting that only this game has, such as steering wheel or controller, is passed to its start program as an option.

[scripts/GameFolder.cs](../scripts/GameFolder.cs) belongs to it. At the first start it asks where the game's files go, and everything lies in that one folder: memory card, keys, quick saves, logs, the build tools and the compiled game. It finds the folder again after an update and after the program was moved. It can also move the files, to another drive too. They are copied and compared first, and only then the old folder goes. A game gives it the name of the folder, the space it needs and the name of its memory card, so that it never takes the folder of another game.

[scripts/DiscImage.cs](../scripts/DiscImage.cs) looks into the chosen image for the window. It knows plain and raw images, reads `SYSTEM.CNF` by the rules of the engine's own setup, and says which disc it is when it is the wrong one. A game gives it the names of the boot programs it accepts, one for each edition.

[scripts/StartProgram.cs](../scripts/StartProgram.cs) puts the three together, so a game writes only its names, its disc and its own settings. It fetches the build tools, starts the game's setup, refuses a second start, shows why a setup failed, and leaves nothing running when it is closed. `python scripts/start_program.py --sdk` makes the EXE from the game's profile and the exported engine, and puts the setup into it that every game shares ([scripts/desktop.py](../scripts/desktop.py)). [start-program.md](start-program.md) has the options, exit codes and messages.

On Linux and macOS the same command makes a tar.gz and an AppImage, or an app. Its start program, [scripts/start_unix.py](../scripts/start_unix.py), asks the same questions in the dialogs of the desktop.

## What counts as an adapter

A feature needs an adapter only when the engine cannot know the answer: which camera is active, which words of memory hold a time step, which button is the brake, whether the car is in a race. Anything a developer would otherwise copy from another port belongs in the engine. The core stays free of racing code. The wide camera shows the form: [ps2/wide.hpp](../runtime/include/ps2/wide.hpp) holds everything that is the same in all games, and the game's own [ps2/wide_game.hpp](../runtime/include/ps2/wide_game.hpp) says where the camera is and which shapes are flat. The empty adapter costs nothing. Racing features sit in an optional layer and report **needs a game adapter** or stay out of the report of a game without that genre.

## The list, and where it stands

The list is [scripts/features.toml](../scripts/features.toml). For each feature it names the place in the source where it is, and the test that proves it. The capability report is made from that during the export, and `ps2run --capabilities` prints it. "Working" means that the code is in this game's source; the last column says whether a test proves it.

This is the report for a racing game without a profile. A test keeps this table equal to the report.

<!-- made by: python scripts/capabilities.py --markdown -->
| Feature | Without a profile | Proof |
|---|---|---|
| Keyboard, mouse and controller, every button can be changed in F1 | Working | `ps2keymaptest` |
| A controller can be unplugged and plugged in again | Working | `ps2padtest` |
| Up to four controllers | Working | `ps2padtest` |
| Pressure of the buttons reaches the game | Working | `ps2padtest` |
| Steering wheel with force feedback (racing games) | Working: with a wheel the system knows | no test: needs a wheel |
| Sticks and triggers in F1: where a trigger begins and ends; with PS2_PAD_STICK_CURVE also the left stick's dead zone and curve | Working | `ps2feeltest` |
| 50 or 60 pictures a second in F1, for a European game whose clocks can follow (--rates names their words) | Working | `ps2ratestest` |
| Steering wheel page in F1 and on F6: every wheel, pedal and button is asked for in the picture (racing games) | Working | `ps2wheelpagetest` |
| Accelerator and brake on the triggers, face buttons stay free (racing games) | Working | `ps2padtest` |
| Trigger travel matched to the game (racing games) | Needs a game adapter: the pressure at which its pedals begin and end |  |
| Window and full screen | Working | `tests/full_screen.py` |
| No pointer over the game; the screen stays awake, and may sleep while the window is minimized or the menu is left alone | Working | `tests/pointer_and_sleep.py` |
| Higher internal resolution | Working: with a graphics card | `tests/scale_cover.py` |
| Picture look: crisp, soft or sharp | Working: with a graphics card | `ps2blitlookstest` |
| Interlaced pictures without double edges where something moves | Working: with a graphics card | `ps2fieldwindowtest` |
| Picture look: FSR 1, sharper edges in a large window | Working: with a graphics card | `ps2fsrtest` |
| Deinterlacing and texture filter | Working | `ps2videofiltertest` |
| The whole picture where a game shrinks it to half the lines (PS2_FULL_PICTURE) | Working | `ps2fullpicturetest` |
| Sharp 2D pictures, hidden picture border | Working | no test: only tried by hand |
| Window size in F1 | Working | `ps2displaysettingstest` |
| VSync in F1, changed while the game runs: off, on, or strict for a system that still tears | Working | `ps2displaysettingstest` |
| Less input lag in F1: no picture waits to be drawn | Working | `ps2displaysettingstest` |
| Pictures a second on the screen, switched in F1 | Working | `ps2displaysettingstest` |
| A game's own rows on the page Display settings (kGameRows) | Working | `ps2quickmenuinputtest` |
| Picture format in F1: 4:3, 16:9 stretched, wide camera | Working | `tests/menu_with_pad.py` |
| 16:9 without stretching or black bars | Needs a game adapter: where its camera is |  |
| 50 or 60 pictures a second, whichever the game is right at | Needs a game adapter: how far it moves on with each picture |  |
| The films before the title can be skipped: F1 and the start window, off at first | Needs a game adapter: where they begin, and what the game does behind them |  |
| More pictures than the game draws | Needs a game adapter: which of its values can be drawn between two steps |  |
| Resolution falls once when the graphics card is too slow | Working | `ps2stretchtest` |
| One hint for each game when a smaller resolution would do; it changes nothing | Working | `ps2slowhinttest` |
| Resolution comes back when the card has time again | Unavailable: the engine lowers it once and leaves it there |  |
| New vector programs are compiled while the game runs and kept | Working: with the compiler that setup installs | `ps2vulivetest` |
| All vector programs prepared before the first start, for every edition | Working: with a boot program that holds them unpacked; otherwise the setup needs its own way | `ps2vupreparetest` |
| Volume, mute, mute in the background, device, slow-motion sound | Working | `tests/audio_menu.py` |
| Mix headroom in F1: loud moments keep their shape | Working | `ps2spu2mixsaturatetest` |
| Starts on a computer without a sound driver | Working | `ps2startsdltest` |
| Sound goes on with another device when one is unplugged | Working | `tests/audio_menu.py` |
| Memory cards with staged writes and backups | Working | `tests/card_writer.py` |
| Quick saves | Working | `tests/quick_load_pads.py` |
| A second start is refused while the game runs | Working | `tests/second_start.py` |
| Log and crash report | Working | `tests/crash_report.py` |
| One file for a report, without private data, made on request | Unavailable: the engine cannot make one yet |  |
| The F1 menu can be used with a controller | Working | `tests/menu_with_pad.py` |
| High contrast, languages, less flashing | Unavailable: the engine has none of them yet |  |
| RetroAchievements | Working: with an account and a build with achievements | no test: needs an account |
| Says which disc is in the image, and whether it is another game or was cut short | Working | `tests/disc_check.py` |
| A slow computer gets as long as it needs for the setup | Working: with a setup that waits with `scripts/patience.py` | `tests/setup_patience.py` |
| One setup at a time, a log with the reason of a failure, nothing left running, a damaged build is noticed | Working: with a setup that runs its work through `scripts/setup_kit.py` | `tests/setup_parts.py` |
| Start window on Windows: the disc image, and the settings of F1 | Working: with a package that builds `scripts/StartWindow.cs` into its start program | `tests/start_window.ps1` |
| One folder for everything on Windows, which the player chooses and can move | Working: with a package that builds `scripts/GameFolder.cs` into its start program | `tests/game_folder.ps1` |
| A wrong disc image is named before the setup begins, on Windows | Working: with a package that builds `scripts/DiscImage.cs` into its start program | `tests/disc_image.ps1` |
| Start program on Windows: a second start, a failed setup and its end are handled | Working: with a package that builds `scripts/StartProgram.cs` into its EXE | `tests/start_program.ps1` |
| Start program on Linux and macOS: disc image, settings and folder in the desktop's own dialogs, as tar.gz, AppImage and app | Working: with a package that `scripts/start_program.py` makes | `tests/start_unix.py` |
| Code that a game loads after its boot program is compiled by the setup | Working: with relocatable modules (SNR2, xff2); further programs need their names in the profile, and code that a game unpacks in memory needs a route | `tests/setup_later.py` |
| On Windows, the build tools that only the setup needed are deleted afterwards | Working: with the tools that `scripts/portable.ps1` installed for this game; the compiler stays, because a game can need it while it runs | `tests/setup_tidy.py` |
| Build tools for a Linux system that has none, without administrator rights | Working: with a package that `scripts/start_program.py --sdk` makes, on a PC with an Intel or AMD processor | `tests/bare_linux.py` |
| Setup from the disc image to the finished game, with nothing but a profile; closed, it goes on where it was | Working: with a package that `scripts/start_program.py --sdk` makes | `tests/whole_setup.py` |
<!-- end -->

The last row is the largest gap. A new port today copies thousands of lines of setup and packaging from an older one. The roadmap therefore treats a shared setup kit as part of the engine's job.
