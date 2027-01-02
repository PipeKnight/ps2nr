# The setup kit's start program (scripts\StartProgram.cs with its three companions), built as a package builds it: an EXE with its support files inside,
# made by the C# compiler of Windows. The build tools, Python and the disc are made up, and the questions to the player are answered by the test.
# No game, no window, no download. Run: powershell -NoProfile -File tests\start_program.ps1
$ErrorActionPreference = 'Stop'
$launcher = @'
using System;
using System.Reflection;
using System.Windows.Forms;
[assembly: AssemblyInformationalVersion("1.2.3-test")]
class Launcher {
    static string Env(string name) { return Environment.GetEnvironmentVariable("TEST_" + name); }
    [STAThread] static int Main(string[] command) {
        var controls = new StartWindow.Setting("controls", "Controls", "Controller", "Wheel|--controls wheel");
        var program = new StartProgram("Made-up Game", "MadeUpGame", "MADE_UP", "MadeUp.ps2", 1, 1, "Made-up Game, Europe, SLES-00000", "SLES_000.00", "SLUS_000.00") {
            Own = new[] {controls}, Help = new[] {"[--controls classic|wheel]"}, Places = new[] {"Quick saves 60 Hz|quick saves 60 Hz"}, Download = "nothing at all"};
        program.Folder.Local = Env("LOCAL");
        program.Folder.Program = Env("PROGRAM");
        program.Message = (text, choice) => {
            Console.WriteLine("BOX " + text.Replace("\n", " / "));
            return !choice || Env("CANCEL") == null;
        };
        program.Window = (window, image) => {
            Console.WriteLine("WINDOW [" + image + "]");
            if (Env("ALWAYS") != null) window.Always = Env("ALWAYS") == "on";
            if (Env("WHEEL") != null) controls.Chosen = 1;
            return Env("IMAGE");
        };
        program.Place = (folder, from) => {
            Console.WriteLine("PLACE [" + from + "]");
            return Env("PLACE");
        };
        program.Held = () => Env("KEY") == "Ctrl" ? Keys.Control : Env("KEY") == "Shift" ? Keys.Shift : Keys.None;
        return program.Run(command);
    }
}
'@
$python = @'
using System;
using System.Diagnostics;
using System.IO;
using System.Text;
using System.Threading;
class Python {
    static string Env(string name) { return Environment.GetEnvironmentVariable(name); }
    static void Say(string line) { File.AppendAllText(Env("TEST_RECORD"), line + "\n", new UTF8Encoding(false)); }
    static int Main(string[] args) {
        if (args.Length > 0 && args[0] == "--sleep") {
            Thread.Sleep(120000);
            return 0;
        }
        Say("PYTHON " + String.Join("|", args));
        Say("DATA " + Env("MADE_UP_DATA"));
        Say("TOOLS " + Env("MADE_UP_TOOLS"));
        Say("FROM " + Env("MADE_UP_SETUP_FROM"));
        Say("TEMP " + Env("TEMP"));
        Say("PATH " + Env("PATH"));
        Say("SUPPORT " + (args.Length > 4 && File.Exists(args[4])));
        Say("INPUT " + Console.OpenStandardInput().ReadByte());  // -1: empty
        Console.WriteLine("python speaks");
        string answers = Env("TEST_ANSWERS"), answer = "0";
        if (File.Exists(answers)) {
            string[] lines = File.ReadAllLines(answers);
            if (lines.Length > 0) {
                answer = lines[0];
                File.WriteAllLines(answers, new ArraySegment<string>(lines, 1, lines.Length - 1));
            }
        }
        if (answer == "log") {
            Directory.CreateDirectory(Path.Combine(Env("MADE_UP_DATA"), "logs"));
            File.WriteAllText(Path.Combine(Env("MADE_UP_DATA"), @"logs\setup-1.log"), "many lines\nThe setup stopped: the drive is full.\n");
            return 1;
        }
        if (answer == "child" || answer == "leave") {
            // through the shell, as an editor is opened, and so that it does not hold the test's pipes
            var child = Process.Start(new ProcessStartInfo(Process.GetCurrentProcess().MainModule.FileName, "--sleep") {UseShellExecute = true, WindowStyle = ProcessWindowStyle.Hidden});
            File.WriteAllText(Env("TEST_CHILDREN") + ".new", child.Id + " " + Process.GetCurrentProcess().Id);
            File.Move(Env("TEST_CHILDREN") + ".new", Env("TEST_CHILDREN"));  // whole or not at all: the test looks for it
            if (answer == "child") Thread.Sleep(120000);
            return 0;
        }
        return int.Parse(answer);
    }
}
'@
$portable = @'
param([string]$Dir, [switch]$ForGame, [switch]$Play)
$ErrorActionPreference = 'Stop'
Import-Module Microsoft.PowerShell.Management, Microsoft.PowerShell.Utility  # as the real one does, and for the same reason
[IO.File]::AppendAllText($env:TEST_RECORD, "PORTABLE $Dir play=$Play`n")
if (-not $ForGame) { exit 9 }
if (-not (Test-Path -LiteralPath "$Dir\python\python.exe")) { [IO.File]::WriteAllText($env:SETUP_FETCHED, '0.2') }
if ($env:TEST_TOOLS -eq 'fail') { [IO.File]::WriteAllText($env:SETUP_REASON, 'no connection to the made-up site'); exit 1 }
foreach ($sub in 'python', 'cmake\bin', 'cmake\doc') { [void][IO.Directory]::CreateDirectory("$Dir\$sub") }
if ($env:TEST_TOOLS -ne 'no python') { [IO.File]::Copy($env:TEST_PYTHON, "$Dir\python\python.exe", $true) }
[IO.File]::WriteAllText("$Dir\cmake\bin\cmake.exe", 'made up')
[IO.File]::WriteAllText("$Dir\cmake\doc\manual.txt", 'made up')
'@

$failed = 0
$took = ''
$starts = @()
function Check([bool]$ok, [string]$what, [string]$more = '') {
    if ($ok) { Write-Host "ok   $what$took" } else { $script:failed++; Write-Host "FAIL ${what}: $more" }
}

# GameFolder.Long: TEMP has the short form C:\Users\LONGNA~1 for some user names, and the program writes the long one
Add-Type -Path "$PSScriptRoot\..\scripts\GameFolder.cs" -ReferencedAssemblies System.Windows.Forms, System.Drawing
$work = Join-Path ([GameFolder]::Long([IO.Path]::GetTempPath())) ('start program ' + [Guid]::NewGuid().ToString('N').Substring(0, 8))
$began = Get-Date
$record = "$work\record.txt"
$answers = "$work\answers.txt"
$children = "$work\children.txt"
$utf8 = New-Object Text.UTF8Encoding $false
$base = @{ TEST_RECORD = $record; TEST_ANSWERS = $answers; TEST_CHILDREN = $children; TEST_PYTHON = "$work\python.exe"; TEST_LOCAL = "$work\local"; TEST_PROGRAM = "$work\program" }

# Starts the program with this command line. Returns its exit code, what it said, and what its parts wrote down
function Begin-Program([string]$line, [hashtable]$more = @{}) {
    [IO.File]::WriteAllText($record, '')
    [IO.File]::Delete($children)
    $info = New-Object Diagnostics.ProcessStartInfo "$work\program\Game.exe", $line
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $info.RedirectStandardOutput = $info.RedirectStandardError = $true
    $info.WorkingDirectory = $work
    foreach ($set in $base, $more) { foreach ($name in $set.Keys) { $info.EnvironmentVariables[$name] = [string]$set[$name] } }
    return [Diagnostics.Process]::Start($info)
}
# The programs of this test that run now, and everything that Windows started since the test began
function Get-Running {
    return @(Get-CimInstance Win32_Process | Where-Object { $_.CreationDate -ge $began -or ([string]$_.CommandLine).Contains($work) } |
        ForEach-Object { "$($_.ProcessId) from $($_.ParentProcessId) $($_.Name) $(if (([string]$_.CommandLine).Contains($work)) { $_.CommandLine })".Trim() }) -join "`n     "
}
function Run([string]$line, [hashtable]$more = @{}, [string[]]$say = @()) {
    [IO.File]::WriteAllLines($answers, $say)
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $process = Begin-Program $line $more
    $out = $process.StandardOutput.ReadToEndAsync()
    $errors = $process.StandardError.ReadToEndAsync()
    if (-not $process.WaitForExit(120000)) {
        $running = Get-Running
        $process.Kill()
        throw "'$line' did not end. Running: $running"
    }
    # Whatever still holds the program's output keeps a launcher waiting, and this test too: it once stood here until its time was over
    if (-not [Threading.Tasks.Task]::WaitAll(@($out, $errors), 20000)) { throw "'$line' has ended, but something still holds its output. Running: $(Get-Running)" }
    $result = @{ Code = $process.ExitCode; Said = $out.Result + $errors.Result; Did = [IO.File]::ReadAllText($record) }
    $script:starts += $clock.Elapsed.TotalSeconds
    $script:took = ' ({0:0.0} s)' -f $clock.Elapsed.TotalSeconds
    $result.All = "exit code $($result.Code)`n$($result.Said)$($result.Did)"
    $result.Calls = @($result.Did -split "`n" | Where-Object { $_ -match '^(PORTABLE|PYTHON) ' } | ForEach-Object { ($_ -split ' ')[0] }) -join ' '
    return $result
}
function Said($result, [string]$text) { return $result.Said.Contains($text) }
function Did($result, [string]$text) { return $result.Did.Contains($text) }

function New-Disc([string]$path, [string]$program) {
    $disc = New-Object byte[] (20 * 2048)
    $text = [Text.Encoding]::ASCII.GetBytes("BOOT2 = cdrom0:\$program;1`r`nVER = 1.00`r`n")
    $put = { param($at, $bytes) [Array]::Copy([byte[]]$bytes, 0, $disc, $at, $bytes.Length) }
    $disc[16 * 2048] = 1
    & $put (16 * 2048 + 1) ([Text.Encoding]::ASCII.GetBytes('CD001'))
    & $put (16 * 2048 + 158) ([BitConverter]::GetBytes([int]18))
    & $put (16 * 2048 + 166) ([BitConverter]::GetBytes([int]46))
    $disc[18 * 2048] = 46
    & $put (18 * 2048 + 2) ([BitConverter]::GetBytes([int]19))
    & $put (18 * 2048 + 10) ([BitConverter]::GetBytes([int]$text.Length))
    $disc[18 * 2048 + 32] = 12
    & $put (18 * 2048 + 33) ([Text.Encoding]::ASCII.GetBytes('SYSTEM.CNF;1'))
    & $put (19 * 2048) $text
    [IO.File]::WriteAllBytes($path, $disc)
}

function Test-Gone([int[]]$ids, [int]$seconds) {
    for ($i = 0; $i -lt $seconds * 10; ++$i) {
        if (-not @($ids | Where-Object { Get-Process -Id $_ -ErrorAction SilentlyContinue })) { return $true }
        Start-Sleep -Milliseconds 100
    }
    return $false
}
function Get-Children { if ([IO.File]::Exists($children)) { return [int[]]([IO.File]::ReadAllText($children) -split ' ') } }

foreach ($sub in 'support\tools', 'program', 'local') { [void][IO.Directory]::CreateDirectory("$work\$sub") }
$left = @()
try {
    [IO.File]::WriteAllText("$work\Launcher.cs", $launcher, $utf8)
    [IO.File]::WriteAllText("$work\Python.cs", $python, $utf8)
    [IO.File]::WriteAllText("$work\support\portable.ps1", $portable, $utf8)
    [IO.File]::WriteAllText("$work\support\tools\desktop.py", '# made up', $utf8)
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    # Entry by entry, with / in the names: the ZIP of a package is made by Python
    $zip = [IO.Compression.ZipFile]::Open("$work\support.zip", 'Create')
    foreach ($file in 'portable.ps1', 'tools/desktop.py') { [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, "$work\support\$file", $file) }
    $zip.Dispose()
    $csc = "$env:SystemRoot\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
    $kit = 'StartProgram.cs', 'StartWindow.cs', 'GameFolder.cs', 'DiscImage.cs' | ForEach-Object { [IO.Path]::GetFullPath("$PSScriptRoot\..\scripts\$_") }
    & $csc /nologo /target:exe /platform:x64 /optimize+ /r:System.Windows.Forms.dll /r:System.Drawing.dll /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll "/resource:$work\support.zip,Support" "/out:$work\program\Game.exe" "$work\Launcher.cs" $kit
    if ($LASTEXITCODE) { throw 'The start program does not compile' }
    & $csc /nologo /target:exe /platform:x64 "/out:$work\python.exe" "$work\Python.cs"
    if ($LASTEXITCODE) { throw 'The made-up Python does not compile' }
    # As a browser leaves it: every run below is one of a downloaded program
    Set-Content -LiteralPath "$work\program\Game.exe" -Stream Zone.Identifier -Value "[ZoneTransfer]`r`nZoneId=3"
    $disc = "$work\disc.iso"
    $other = "$work\other.iso"
    New-Disc $disc 'SLES_000.00'
    New-Disc "$work\usa.iso" 'SLUS_000.00'
    New-Disc $other 'SLES_999.99'
    $beside = "$work\program\MadeUpGame"
    $usual = "$work\local\MadeUpGame"
    $start = @{ TEST_IMAGE = $disc; TEST_PLACE = $beside }

    # --- questions that change nothing
    $r = Run '--version'
    Check ($r.Code -eq 0 -and (Said $r 'Made-up Game 1.2.3-test')) 'the version' $r.All
    $r = Run '--help'
    Check ($r.Code -eq 0 -and (Said $r '--inspect-disc') -and (Said $r '[--controls classic|wheel]') -and (Said $r 'SLES-00000')) 'the help, with the options of the game' $r.All
    $r = Run '--where'
    Check ($r.Code -eq 0 -and (Said $r "$usual\MadeUp.ps2") -and (Said $r "$usual\quick saves 60 Hz") -and (Said $r 'Nothing is there yet')) 'where the files would be' $r.All
    $r = Run "--inspect-disc --disc `"$disc`""
    Check ($r.Code -eq 0 -and $r.Said.Trim() -eq 'SLES-00000') 'looks at a disc' $r.All
    $r = Run "--inspect-disc --disc `"$work\usa.iso`""
    Check ($r.Code -eq 0 -and $r.Said.Trim() -eq 'SLUS-00000') 'and says which of two editions it is' $r.All
    $r = Run "--inspect-disc --disc `"$other`""
    Check ($r.Code -eq 1 -and (Said $r 'SLES_999.99') -and -not (Said $r 'wrong-input') -and -not (Said $r 'BOX')) 'another game is refused' $r.All
    $r = Run "--prepare --disc `"$other`""
    Check ($r.Code -eq 1 -and (Said $r 'wrong-input game This disc starts') -and -not $r.Calls) 'a launcher is told to ask for another image' $r.All
    $r = Run '--prepare'
    Check ($r.Code -eq 1 -and (Said $r 'add --disc IMAGE')) 'no image, nobody to ask' $r.All
    $r = Run '--move'
    Check ($r.Code -eq 1 -and (Said $r 'BOX There are no files of the game to move yet.')) 'nothing to move' $r.All
    Check (-not (Test-Path -LiteralPath $usual) -and -not (Test-Path -LiteralPath $beside)) 'none of this made a folder'

    # --- a launcher, which says where the files go
    $odd = "$work\Spiel [x] " + [char]0xE4 + [char]0x65E5 + [char]0x672C
    $r = Run "--direct --data-dir `"$odd`" --disc `"$disc`""
    Check ($r.Code -eq 1 -and (Said $r 'not prepared yet; run --prepare') -and -not $r.Calls) '--direct does not set anything up' $r.All
    $r = Run "--prepare --data-dir `"$odd`" --disc `"$disc`" --name `"a \`"b\`" c\\`" end"
    Check ($r.Code -eq 0 -and $r.Calls -eq 'PORTABLE PYTHON' -and (Did $r "PORTABLE $odd\cache\portable play=False")) 'the tools first, then the setup' $r.All
    Check ((Did $r "|--prepare|--data-dir|$odd|--disc|$disc|--name|a `"b`" c\|end`n") -and $r.Did -match 'PYTHON -I\|-X\|utf8\|-B\|[^|]*\\tools\\desktop\.py\|') 'every option arrives as it was given' $r.All
    Check ((Did $r "DATA $odd`n") -and (Did $r "TOOLS `n") -and (Did $r 'SUPPORT True') -and (Did $r "FROM 0.2`n") -and (Did $r 'INPUT -1') -and (Said $r 'python speaks')) 'folder, support files, an empty input, and its words' $r.All
    Check ($r.Did -match "PATH ([^\n]*?)\\cmake\\bin;[^\n]*python;" -and -not $Matches[1].Contains('[')) 'CMake runs from a folder without brackets' $r.All
    $temporary = if ($r.Did -match 'PYTHON -I\|-X\|utf8\|-B\|([^|]*)\\tools\\desktop\.py') { $Matches[1] }
    Check ($temporary -and -not (Test-Path -LiteralPath $temporary) -and -not (Test-Path -LiteralPath "$odd\disc.txt")) 'the support files are gone afterwards, and nothing is remembered' $temporary
    $r = Run "--direct --data-dir `"$odd`" --disc `"$disc`""
    Check ($r.Code -eq 0 -and $r.Calls -eq 'PYTHON' -and (Said $r 'python speaks')) 'the finished game starts without the tools, and its words are passed on without a console' $r.All
    $r = Run "--prepare --data-dir `"$odd`" --disc `"$disc`"" @{} 'log'
    Check ($r.Code -eq 1 -and -not (Said $r 'BOX')) 'a launcher gets the exit code and no window' $r.All

    # --- the player's first start
    $r = Run '' @{}
    Check ($r.Code -eq 0 -and (Said $r 'WINDOW []') -and -not (Said $r 'PLACE') -and -not $r.Calls) 'the window is closed: nothing happens' $r.All
    $r = Run '' @{ TEST_IMAGE = $disc }
    Check ($r.Code -eq 0 -and (Said $r 'PLACE []') -and -not $r.Calls -and -not (Test-Path -LiteralPath $beside)) 'no folder is chosen: nothing happens' $r.All
    $r = Run '' ($start + @{ TEST_WHEEL = '1' })
    Check ($r.Code -eq 0 -and $r.Calls -eq 'PORTABLE PYTHON' -and (Did $r "|--disc|$disc|--controls|wheel`n")) 'the image and the settings of the window go to the setup' $r.All
    Check ($r.Did -match ('TEMP ' + [regex]::Escape("$beside\cache\temp\"))) 'temporary files stay in the folder' $r.All
    Check ([IO.File]::ReadAllText("$beside\disc.txt") -eq $disc -and [IO.File]::ReadAllText("$beside\start.txt").Contains('controls = --controls wheel') -and (Test-Path -LiteralPath "$beside\About this folder.txt")) 'image and settings are kept' $r.All
    $r = Run '--prepare'
    Check ($r.Code -eq 0 -and (Did $r "|--prepare|--disc|$disc`n") -and -not (Said $r 'WINDOW')) 'with options alone the last image counts' $r.All
    Check (Did $r "FROM `n") 'nothing was fetched: the bar of the setup begins at 0' $r.All

    # --- the next starts
    $r = Run '' ($start + @{ TEST_ALWAYS = 'off' })
    Check ($r.Code -eq 0 -and (Said $r "WINDOW [$disc]") -and -not (Said $r 'PLACE') -and (Said $r 'hold Ctrl')) 'the window again, the folder no more' $r.All
    $r = Run '' $start
    Check ($r.Code -eq 0 -and -not (Said $r 'WINDOW') -and $r.Calls -eq 'PORTABLE PYTHON' -and (Did $r '|--controls|wheel')) 'switched off, it stays away, and the settings still count' $r.All
    $r = Run '' ($start + @{ TEST_KEY = 'Ctrl' })
    Check ($r.Code -eq 0 -and (Said $r 'WINDOW')) 'Ctrl brings it back' $r.All
    $r = Run '--settings' $start
    Check ($r.Code -eq 0 -and (Said $r 'WINDOW') -and -not (Did $r '--settings')) 'and so does --settings' $r.All
    [IO.File]::WriteAllText("$beside\disc.txt", $other)
    $r = Run '' $start
    Check ($r.Code -eq 0 -and (Said $r "WINDOW [$other]") -and [IO.File]::ReadAllText("$beside\disc.txt") -eq $disc) 'an image that is the wrong one now is asked for again' $r.All

    # --- what can go wrong
    $r = Run '' $start '3'
    Check ($r.Code -eq 3 -and (Said $r 'BOX The game is already running.')) 'the setup says that the game runs' $r.All
    [void][IO.Directory]::CreateDirectory("$beside\cache\setup")
    [IO.File]::WriteAllText("$beside\cache\setup\setup.lock", 'lock')
    $lock = [IO.File]::Open("$beside\cache\setup\setup.lock", 'Open', 'ReadWrite', 'ReadWrite')
    $lock.Lock(0, 1)
    $r = Run '' ($start + @{ TEST_KEY = 'Ctrl' })
    $lock.Dispose()
    Check ($r.Code -eq 3 -and (Said $r 'BOX The game or its setup is still running.') -and -not (Said $r 'WINDOW') -and -not $r.Calls) 'a second start is refused before the window' $r.All
    $r = Run '' $start 'log'
    Check ($r.Code -eq 1 -and (Said $r 'BOX The setup stopped: the drive is full. / ') -and (Said $r 'To move the game''s files to another drive, hold Shift')) 'the last words of the log are shown, and what helps' $r.All
    $r = Run '' $start '7'
    Check ($r.Code -eq 7 -and (Said $r 'BOX Made-up Game stopped with an error.') -and -not (Said $r 'the drive is full')) 'an older log is not taken for the reason' $r.All
    $r = Run '' ($start + @{ TEST_TOOLS = 'fail' })
    $written = @(Get-ChildItem -LiteralPath "$beside\logs" -Filter 'setup-2*.log' | ForEach-Object { [IO.File]::ReadAllText($_.FullName) }) -join ''
    Check ($r.Code -eq 1 -and $r.Calls -eq 'PORTABLE' -and (Said $r 'BOX The setup stopped: The build tools could not be installed: no connection to the made-up site') -and $written.Contains('no connection')) 'without the tools: the reason, on the screen and in a log' $r.All
    [IO.Directory]::Delete("$beside\cache\portable", $true)
    $r = Run '' ($start + @{ TEST_TOOLS = 'no python' })
    Check ($r.Code -eq 1 -and (Said $r 'A virus scanner may have removed it')) 'Python is gone after the installation' $r.All

    # --- after the setup has deleted its tools
    $r = Run '' $start
    $tidied = "$beside\cache\portable\tidied.txt"
    [IO.File]::WriteAllText($tidied, 'made up')
    $r = Run '' $start
    Check ($r.Code -eq 0 -and (Did $r 'play=True') -and (Did $r "TOOLS tidied`n") -and -not ($r.Did -match 'PATH [^\n]*cmake') -and (Test-Path -LiteralPath $tidied)) 'a finished game needs few tools' $r.All
    $r = Run '' ($start + @{ TEST_CANCEL = '1' }) '8'
    Check ($r.Code -eq 0 -and $r.Calls -eq 'PORTABLE PYTHON' -and (Said $r 'needs nothing at all from the internet') -and (Test-Path -LiteralPath $tidied)) 'it has to be built again, but not now' $r.All
    $r = Run '' $start '8', '0'
    Check ($r.Code -eq 0 -and $r.Calls -eq 'PORTABLE PYTHON PORTABLE PYTHON' -and (Did $r 'play=False') -and (Said $r 'progress 0.00 Downloading') -and -not (Test-Path -LiteralPath $tidied)) 'all tools are fetched, and the setup goes on' $r.All

    # --- nothing stays behind, except what the player opened
    [IO.File]::WriteAllText($answers, "child`n")
    $process = Begin-Program '' $start
    for ($i = 0; $i -lt 600 -and -not (Get-Children); ++$i) { Start-Sleep -Milliseconds 100 }
    $ids = @(Get-Children)
    $left += $ids
    $process.Kill()
    Check ($ids.Count -eq 2 -and (Test-Gone $ids 20)) 'the program is ended by force: everything behind it ends too' "$ids"
    $r = Run '' $start 'leave'
    $ids = @(Get-Children)
    $left += $ids
    Check ($r.Code -eq 0 -and $ids.Count -eq 2 -and (Get-Process -Id $ids[0] -ErrorAction SilentlyContinue)) 'the game ends: an editor that it opened stays' $r.All
    Stop-Process -Id $ids[0] -Force -ErrorAction SilentlyContinue
    [void](Test-Gone $ids 20)

    # --- moving
    [IO.File]::WriteAllText("$beside\MadeUp.ps2", 'the memory card')
    $r = Run '--where'
    Check ($r.Code -eq 0 -and (Said $r "$beside\MadeUp.ps2") -and -not (Said $r 'Nothing is there yet')) 'where the files are' $r.All
    $r = Run "--move `"$work\elsewhere`""
    Check ($r.Code -eq 0 -and -not (Said $r 'BOX') -and [IO.File]::ReadAllText("$work\elsewhere\MadeUp.ps2") -eq 'the memory card' -and -not (Test-Path -LiteralPath $beside)) 'moved as the option says' $r.All
    $r = Run '' @{ TEST_KEY = 'Shift'; TEST_PLACE = $beside }
    Check ($r.Code -eq 0 -and (Said $r "PLACE [$work\elsewhere]") -and (Said $r 'BOX The game''s files are now in') -and (Test-Path -LiteralPath "$beside\MadeUp.ps2")) 'moved with Shift' $r.All
    $r = Run '' $start
    Check ($r.Code -eq 0 -and $r.Calls -eq 'PORTABLE PYTHON' -and (Did $r "DATA $beside`n")) 'and the game starts from there' $r.All
} finally {
    foreach ($id in $left) { Get-Process -Id $id -ErrorAction SilentlyContinue | Where-Object { $_.ProcessName -eq 'python' } | Stop-Process -Force -ErrorAction SilentlyContinue }
    for ($i = 0; $i -lt 20 -and (Test-Path -LiteralPath $work); ++$i) {
        try { [IO.Directory]::Delete($work, $true) } catch { Start-Sleep -Milliseconds 250 }
    }
}
if ($starts) { Write-Host ('note: {0} starts of the program in {1:0} s, the slowest {2:0.0} s' -f $starts.Count, ($starts | Measure-Object -Sum).Sum, ($starts | Measure-Object -Maximum).Maximum) }
Write-Host "start program: $failed failed"
if ($failed) { exit 1 }
