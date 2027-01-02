# The start program

A port for Windows is one EXE; [Linux and macOS](#linux-and-macos) follow below. It asks for the disc image, the settings and the folder, fetches the build tools, and hands over to the game's own setup. All that is the same in every game is in [scripts/StartProgram.cs](../scripts/StartProgram.cs), which uses [StartWindow.cs](../scripts/StartWindow.cs), [GameFolder.cs](../scripts/GameFolder.cs) and [DiscImage.cs](../scripts/DiscImage.cs). This page says what the parts expect of each other. [tests/start_program.ps1](../tests/start_program.ps1) checks it with a made-up game.

## What a game brings

1. A profile with its name and its discs. `[start]` in it holds the names of the folder and the memory card, the kinds of disc images and settings of its own. Without `[start]` they follow from the title. [scripts/game_profile.py](../scripts/game_profile.py) lists the lines.
2. The engine, as `scripts/export_backend.py` exports it for this game.

One command makes the program from these two:

```
python scripts/start_program.py --profile my-game.toml --version 1.0.0 --sdk engine.zip --out FOLDER --icon my.ico
```

It writes `Launcher.cs` and a ZIP with the setup and the tool installer, and compiles both with the C# compiler that is a part of Windows. On another system it stops before that last step. The installer in the ZIP has no parts for developers. [tests/start_kit.py](../tests/start_kit.py) checks all of it.

The setup in the ZIP is then [scripts/desktop.py](../scripts/desktop.py), the same for every game: it looks at the disc, fetches the libraries, builds the translator, translates and compiles the game, compiles the vector programs, prepares the graphics card, and deletes what only the compiler needed. Closed at any point, it goes on where it was. [tests/whole_setup.py](../tests/whole_setup.py) does all of that with a made-up game.

`--support FOLDER` adds files of the game's own: `entries.txt` with code that the translator does not find, licences, or a `tools/desktop.py` that takes the place of the shared one. A game needs its own when its vector programs are not in the boot program. Switches of the engine that a game needs stand in its profile, under `[setup]`.

A released game must keep the names it has, because its players' files lie under them. So the command refuses a game of `profiles/` that does not have them in its profile yet.

A game that wants more can write its own `Launcher.cs`; the head of `StartProgram.cs` shows one. Then it can add lines to `--help` and `--where` too.

## Linux and macOS

The same command makes the packages for the system it runs on, or for another one with `--system`:

| `--system` | What it makes | Where |
|---|---|---|
| `linux` | `SomeGameRecomp-Linux-x64.tar.gz`, and with `--appimage --icon my.png` an AppImage | The tar.gz on every system, the AppImage on Linux. It downloads the tool of the AppImage project |
| `macos` | `SomeGameRecomp.app`, and the app as ZIP and disk image | On a Mac. The app is signed for no developer, so macOS asks the player before the first start |

[scripts/start_unix.py](../scripts/start_unix.py) takes the place of `StartProgram.cs` there. Options, exit codes, lines for a launcher and the files in the game's folder are the same as on this page. It runs on the system's Python, 3.9 or newer, and lies in `start/`, apart from the game's own `tools/`. [tests/start_unix.py](../tests/start_unix.py) checks it. What is different:

- The questions appear in the dialogs of the desktop: `zenity`, `kdialog` or Apple's own. The start window is a list there; choosing a line changes it. Without a desktop the same list comes in the terminal.
- No key has to be held. The files are moved from the start window. When that is switched off, `--settings` shows it, on Linux also the second entry in the menu of the program's icon, and on a Mac holding Shift or Option during the start.
- While the setup runs, a window shows how far it is. On a Mac that is one of the Terminal.
- The usual folder is `~/.local/share/SomeGameRecomp`, or `~/Library/Application Support/SomeGameRecomp`. The first start asks for it.
- `SOME_GAME_DATA` in the environment does the same as `--data-dir`.
- There is no `portable.ps1`. The setup uses Clang, CMake, Ninja and SDL2 of the system. If one of them is missing on a Linux PC, it downloads a set of its own, about 320 MB from conda-forge, and needs no administrator rights ([scripts/linux_tools.py](../scripts/linux_tools.py)). The set lies in the game's folder, or in `~/.local/share/game-build-tools` when that folder has a character in its name that CMake cannot work with. [tests/bare_linux.py](../tests/bare_linux.py) does all of it in an empty system. On a Mac the setup says what to install.

## Options

Without options the program is for a player: it may show windows. With options it never does, except for `--move` without a folder and for `--settings`.

| Option | What it does |
|---|---|
| `--disc IMAGE` | The disc image. Without it, the one of the last start without options counts |
| `--inspect-disc` | Looks at the image and prints the serial number, such as `SLES-00000` |
| `--prepare` | Sets the game up without starting it |
| `--direct` | Starts a finished game without any setup, and without a console window of its own |
| `--data-dir DIR` | Where the game's files go. The caller decides then: nothing is remembered, and temporary files go where Windows wants them |
| `--setup-dir DIR` | Where the compiled game goes, for `--where`. The game's setup has to know it too |
| `--settings` | Shows the start window, also when it is switched off |
| `--move [DIR]` | Moves the game's files |
| `--where`, `--version`, `--help` | Print and end |

Everything else goes to `tools/desktop.py` as it is, and so do the options above it that it needs: `--disc`, `--prepare`, `--direct`, `--data-dir` and `--setup-dir`. A player can hold Shift at the start to move the files, and Ctrl to see the window.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | All is well, or the player closed a window |
| 1 | It failed. The last line says why |
| 3 | The game or its setup is running already |
| 8 | From `tools/desktop.py` only: the game has to be compiled again, and the tools for it were deleted. The program fetches them and calls it again. With `--direct` the code is passed on |

Any other code of `tools/desktop.py` is passed on as it is.

## Lines for a launcher

| Line | Meaning |
|---|---|
| `wrong-input game TEXT` | With `--prepare`: this is another disc, ask for the image again |
| `progress 0.25 TEXT` | How far the setup is, from 0 to 1. `portable.ps1` prints them up to 0.2, `tools/desktop.py` the rest |

## What the program does for the two others

`portable.ps1` is the engine's own [scripts/portable.ps1](../scripts/portable.ps1). It is called with `-Dir FOLDER -ForGame`, and with `-Play` too when a finished game needs only the tools to start. It ends with 0 when they are there. Two programs never install into the same folder at once.

- It prints `progress` lines from 0 to 0.2 while it downloads and unpacks, about twice a second while anything moves. A download that breaks off goes on where it was.
- If it fails, it writes the reason into the file that `SETUP_REASON` names.
- If it had to fetch anything, it writes `0.2` into the file that `SETUP_FETCHED` names. The setup's own bar goes on from there.
- A file that the player downloaded by hand counts when it lies in `cache/downloads`.
- It loads the two PowerShell modules it needs by name, before its first command. Otherwise Windows PowerShell looks through every module of the computer for that command, at each start of the game, because the start program gives it an empty list of modules. A script of your own in its place has to do the same.

`tools/desktop.py` runs on the fetched Python (`-I -X utf8 -B`), with this around it:

- `SOME_GAME_DATA` is the folder with the game's files. `SOME_GAME_TOOLS` is `tidied` when only the tools to start are there.
- `SOME_GAME_SETUP_FROM` is how much of the bar is used already, such as `0.2`. It is missing when no tool was fetched.
- `PATH` has the build tools and the system folder, nothing else. `CXX` is `clang++`.
- Its input is empty. `TEMP` lies in the game's folder, unless the caller chose the folder.
- It writes the setup's log to `logs/setup-*.log`. When it fails, it ends the log with `The setup stopped: ` and the reason, which the player then sees.
- While a setup or the game runs, it holds the first byte of `cache/setup/setup.lock`. A second one ends with 3.
- It may delete tools that only a setup needs, and writes `cache/portable/tidied.txt` then.

If the start program is ended by force, everything it started ends with it. When the game has ended, an editor opened from F1 stays.

### Written once for every game

[scripts/setup_kit.py](../scripts/setup_kit.py) keeps most of these promises for a setup that runs its work through it: the exit codes, `wrong-input`, the bar that goes on after the download, the lock, the log with its last line, and the list that shows whether a finished build was damaged. [scripts/together.py](../scripts/together.py) starts the parts of a setup so that they end with it, on all three systems. They came from the setups of my released ports. [tests/setup_parts.py](../tests/setup_parts.py) proves them with made-up setups that are refused, closed and ended by force.

## The folder

| Name | What it is |
|---|---|
| `SomeGame.ps2`, `keys.ini`, `states`, `logs` | The player's own: memory card, settings, quick saves, logs |
| `disc.txt`, `start.txt`, `About this folder.txt` | The disc image, what the start window remembers, and a word to the player |
| `cache/portable`, `cache/setup`, `cache/temp` | Build tools, the compiled game, temporary files. All can be made again |

`%LOCALAPPDATA%\SomeGameRecomp.txt` says where the folder is, if it is not in the usual place.

A game never goes into the folder of another one, and not into a folder inside it: moved or deleted together, its memory card would be gone. The program knows such a folder by its memory card, or by the first line of `About this folder.txt`, which is the game's title.

## Not in it yet

- CMake, Ninja and SDL2 for a Mac that has none, and the tools for Linux on other processors than Intel's and AMD's.
- Nobody has looked at the dialogs on a real desktop yet. The tests use programs in their place.
- The shared setup does not delete the build tools on Windows when it is done, as my released ports do.
- It translates the boot program, the relocatable modules on the disc and the programs that the profile names. Code that a game unpacks in memory is only found on a route.
