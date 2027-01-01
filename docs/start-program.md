# The start program on Windows

A port for Windows is one EXE. It asks for the disc image, the settings and the folder, fetches the build tools, and hands over to the game's own setup. All that is the same in every game is in [scripts/StartProgram.cs](../scripts/StartProgram.cs), which uses [StartWindow.cs](../scripts/StartWindow.cs), [GameFolder.cs](../scripts/GameFolder.cs) and [DiscImage.cs](../scripts/DiscImage.cs). This page says what the parts expect of each other. [tests/start_program.ps1](../tests/start_program.ps1) checks it with a made-up game.

## What a game brings

1. A `Launcher.cs` with the game's names. The head of `StartProgram.cs` shows a whole one.
2. A ZIP with `portable.ps1` and `tools/desktop.py`, and with whatever these two need.
3. Optional: settings of its own, more lines for `--help` and `--where`, and the names of more tool folders.

The C# compiler of Windows puts them together:

```
%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319\csc.exe /target:exe /platform:x64 /optimize+ /win32icon:icon.ico
  /r:System.Windows.Forms.dll /r:System.Drawing.dll /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll
  /resource:support.zip,Support /out:SomeGame.exe Launcher.cs StartProgram.cs StartWindow.cs GameFolder.cs DiscImage.cs
```

The version comes from `AssemblyInformationalVersion` in `Launcher.cs`.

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
| `progress 0.25 TEXT` | How far the setup is, from 0 to 1. `tools/desktop.py` prints them, and the program prints one when it has to fetch the tools again |

## What the program does for the two others

`portable.ps1` is called with `-Dir FOLDER`, and with `-Play` when a finished game needs only the tools to start. It ends with 0 when they are there. If it fails, it may write one line with the reason into the file that `SETUP_REASON` names. Two programs never install into the same folder at once.

`tools/desktop.py` runs on the fetched Python (`-I -X utf8 -B`), with this around it:

- `SOME_GAME_DATA` is the folder with the game's files. `SOME_GAME_TOOLS` is `tidied` when only the tools to start are there.
- `PATH` has the build tools and the system folder, nothing else. `CXX` is `clang++`.
- Its input is empty. `TEMP` lies in the game's folder, unless the caller chose the folder.
- It writes the setup's log to `logs/setup-*.log`. When it fails, it ends the log with `The setup stopped: ` and the reason, which the player then sees.
- While a setup or the game runs, it holds the first byte of `cache/setup/setup.lock`. A second one ends with 3.
- It may delete tools that only a setup needs, and writes `cache/portable/tidied.txt` then.

If the start program is ended by force, everything it started ends with it. When the game has ended, an editor opened from F1 stays.

## The folder

| Name | What it is |
|---|---|
| `SomeGame.ps2`, `keys.ini`, `states`, `logs` | The player's own: memory card, settings, quick saves, logs |
| `disc.txt`, `start.txt`, `About this folder.txt` | The disc image, what the start window remembers, and a word to the player |
| `cache/portable`, `cache/setup`, `cache/temp` | Build tools, the compiled game, temporary files. All can be made again |

`%LOCALAPPDATA%\SomeGameRecomp.txt` says where the folder is, if it is not in the usual place.

## Not in it yet

Linux and macOS, one shared `tools/desktop.py`, progress while the tools are fetched, and a `Launcher.cs` written from the game's profile.
