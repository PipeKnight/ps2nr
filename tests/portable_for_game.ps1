# scripts\portable.ps1 -ForGame, as the start program of a packaged game calls it: fewer tools, a bar that always moves, words for a player.
# Made-up tools from a small server in this test, slow enough to be watched. Run: powershell -NoProfile -File tests\portable_for_game.ps1
# -Installer: another copy of it, such as the one in a player's program
param([string]$Installer = (Join-Path (Split-Path -Parent $PSScriptRoot) 'scripts\portable.ps1'))
$ErrorActionPreference = 'Stop'
$failed = 0
function Check([bool]$ok, [string]$what, [string]$more = '') {
    if ($ok) { Write-Host "ok   $what" } else { $script:failed++; Write-Host "FAIL ${what}: $more" }
}
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

// Sends the files of one folder in 20 pieces, 120 ms apart. The download of the largest tool breaks off once in the middle, without an error, as a proxy may end it.
public static class SlowServer {
    static TcpListener listener;
    static volatile bool stopped;
    public static readonly List<string> Asked = new List<string>(), Faults = new List<string>();

    public static int Start(string folder) {
        listener = new TcpListener(IPAddress.Loopback, 0);
        listener.Start();
        var thread = new Thread(() => {
            for (;;) {
                // Nothing may leave this thread: Windows PowerShell 5.1 then dies some seconds later, without a word and with a small number as its exit code
                try {
                    using (TcpClient client = listener.AcceptTcpClient()) Answer(client.GetStream(), folder);
                } catch (Exception e) {
                    if (stopped) return;
                    lock (Faults) Faults.Add(e.GetType().Name + ": " + e.Message);
                    Thread.Sleep(50);
                }
            }
        });
        thread.IsBackground = true;
        thread.Start();
        return ((IPEndPoint)listener.LocalEndpoint).Port;
    }

    public static void Stop() {
        stopped = true;
        listener.Stop();
    }

    static void Answer(NetworkStream stream, string folder) {
        string head = "";
        int c;
        while (!head.EndsWith("\r\n\r\n") && (c = stream.ReadByte()) >= 0) head += (char)c;
        string name = Regex.Match(head, @"^GET /(\S+)").Groups[1].Value;
        Match range = Regex.Match(head, @"Range: bytes=(\d+)-", RegexOptions.IgnoreCase);
        int from = range.Success ? int.Parse(range.Groups[1].Value) : 0;
        lock (Asked) Asked.Add(name + " " + from);
        byte[] data = File.ReadAllBytes(Path.Combine(folder, name));
        byte[] answer = Encoding.ASCII.GetBytes((from > 0 ? "HTTP/1.1 206 Partial Content\r\nContent-Range: bytes " + from + "-" + (data.Length - 1) + "/" + data.Length : "HTTP/1.1 200 OK") +
            "\r\nContent-Length: " + (data.Length - from) + "\r\nConnection: close\r\n\r\n");
        stream.Write(answer, 0, answer.Length);
        int piece = data.Length / 20 + 1;
        for (int at = from; at < data.Length; at += piece) {
            if (from == 0 && at > data.Length / 2 && name.StartsWith("llvm")) return;
            stream.Write(data, at, Math.Min(piece, data.Length - at));
            Thread.Sleep(120);
        }
    }
}
'@

$work = Join-Path ([IO.Path]::GetTempPath()) ('portable for game ' + [Guid]::NewGuid().ToString('N').Substring(0, 8))
[void][IO.Directory]::CreateDirectory("$work\site")
$tar = Join-Path $env:SystemRoot 'System32\tar.exe'

# One made-up tool: a program that says its name, and a few hundred small files, as real ones have
function New-Tool([string]$name, [string]$probe, [int]$files) {
    $zip = [IO.Compression.ZipFile]::Open("$work\site\$name.zip", 'Create')
    [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, "$work\tool.exe", "top/$($probe.Replace('\', '/'))")
    $noise = New-Object byte[] 4000
    $random = New-Object Random 1
    for ($i = 0; $i -lt $files; ++$i) {
        $random.NextBytes($noise)
        $stream = $zip.CreateEntry("top/files/$i.bin").Open()
        $stream.Write($noise, 0, $noise.Length)
        $stream.Dispose()
    }
    $zip.Dispose()
    $hash = (Get-FileHash -LiteralPath "$work\site\$name.zip" -Algorithm SHA256).Hash.ToLower()
    return "@{ Name = '$name'; Title = '$name 1.0'; File = '$name.zip'; Url = 'http://127.0.0.1:PORT/$name.zip'; Sha256 = '$hash'; Size = $((Get-Item -LiteralPath "$work\site\$name.zip").Length); Top = 'top'; Probe = '$probe' }"
}

# The installer with these tools instead of the real ones, in a PowerShell of its own, as the start program runs it
function Install([string]$into, [string]$options, [string]$port, [string]$before = '') {
    $script = "`$env:SETUP_REASON = '$work\reason.txt'; `$env:SETUP_FETCHED = '$work\fetched.txt'; $before . '$installer' -Dir '$into' $options; `$given = @(`$tools | ForEach-Object { `$_.Name }); " +
              "`$tools = @(@($($script:tools.Replace('PORT', $port))) | Where-Object { `$given -contains `$_.Name }); Start-Main"
    foreach ($file in 'reason.txt', 'fetched.txt') { [IO.File]::Delete("$work\$file") }
    $out = @(& powershell.exe -NoProfile -ExecutionPolicy Bypass -Command $script)
    return @{ Code = $LASTEXITCODE; Lines = $out; All = "exit code $LASTEXITCODE`n" + ($out -join "`n") }
}
function Get-Bar($result) { @($result.Lines | ForEach-Object { if ($_ -match '^progress (\d\.\d\d) \S') { [double]::Parse($Matches[1], [Globalization.CultureInfo]::InvariantCulture) } }) }
function Test-Rising([double[]]$bar) { for ($i = 1; $i -lt $bar.Count; ++$i) { if ($bar[$i] -lt $bar[$i - 1]) { return $false } }; return $true }

try {
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.File]::WriteAllText("$work\tool.cs", 'class Tool { static void Main() { System.Console.WriteLine("made-up tool"); } }')
    & "$env:SystemRoot\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:exe "/out:$work\tool.exe" "$work\tool.cs"
    if ($LASTEXITCODE) { throw 'The made-up tool does not compile' }
    $tools = @((New-Tool 'llvm-mingw' 'bin\clang++.exe' 600), (New-Tool 'cmake' 'bin\cmake.exe' 50), (New-Tool 'ninja' 'ninja.exe' 1), (New-Tool 'python' 'python.exe' 50),
               (New-Tool 'mingit' 'usr\bin\sh.exe' 1)) -join ', '
    $port = [string][SlowServer]::Start("$work\site")

    $r = Install "$work\a" '-ForGame' $port
    $bar = Get-Bar $r
    $there = @(Get-ChildItem -LiteralPath "$work\a" -Directory | ForEach-Object { $_.Name } | Sort-Object) -join ' '
    Check ($r.Code -eq 0 -and $there -eq 'cmake llvm-mingw ninja python') 'the four tools of a game, and nothing for developers' "$there`n$($r.All)"
    Check ($bar.Count -ge 8 -and (Test-Rising $bar) -and $bar[-1] -eq 0.2 -and @($bar | Sort-Object -Unique).Count -ge 6) 'the bar moves from 0 to 0.2 and never back' "$($bar -join ' ')`n$($r.All)"
    Check (@($r.Lines -match '^progress .* Downloading the build tools: llvm-mingw, \d').Count -ge 2 -and @($r.Lines -match '^progress .* Unpacking the build tools: llvm-mingw').Count -ge 1) 'it says what it is doing' $r.All
    Check (@([SlowServer]::Asked -match '^llvm-mingw\.zip [1-9]').Count -eq 1 -and @($r.Lines -match 'trying again').Count -ge 1) 'a download that breaks off goes on where it was' (([SlowServer]::Asked -join ', ') + "`n" + $r.All)
    Check ([IO.File]::ReadAllText("$work\fetched.txt") -eq '0.2' -and -not (Test-Path -LiteralPath "$work\reason.txt")) 'the setup hears how far the bar is' $r.All
    Check ((Test-Path -LiteralPath "$work\a\llvm-mingw\files\599.bin") -and -not ($r.All -match '@app|shell\.cmd|setup\.sh')) 'every file is there, and no word is meant for developers' $r.All

    $r = Install "$work\a" '-ForGame' $port
    Check ($r.Code -eq 0 -and (Get-Bar $r).Count -eq 0 -and -not (Test-Path -LiteralPath "$work\fetched.txt")) 'the second time there is nothing to do' $r.All
    Remove-Item -LiteralPath "$work\a\cmake", "$work\a\ninja" -Recurse -Force
    $r = Install "$work\a" '-ForGame -Play' $port
    Check ($r.Code -eq 0 -and (Get-Bar $r).Count -eq 0 -and -not (Test-Path -LiteralPath "$work\a\cmake")) 'a finished game does without CMake and Ninja' $r.All
    $r = Install "$work\a" '-ForGame' $port
    $bar = Get-Bar $r
    Check ($r.Code -eq 0 -and $bar.Count -ge 2 -and $bar[-1] -eq 0.2 -and (Test-Rising $bar) -and (Test-Path -LiteralPath "$work\a\ninja\ninja.exe")) 'after an update only these two come back, over the whole fifth' $r.All

    $r = Install "$work\b" '-ForGame -Play' $port "`$env:PS2_PORTABLE_TAR = '$work\none.exe';"
    $bar = Get-Bar $r
    Check ($r.Code -eq 0 -and $bar[-1] -eq 0.2 -and (Test-Rising $bar) -and @(Get-ChildItem -LiteralPath "$work\b\llvm-mingw\files").Count -eq 600) 'without tar.exe too' $r.All

    [IO.File]::WriteAllBytes("$work\site\python.zip", (New-Object byte[] (Get-Item -LiteralPath "$work\site\python.zip").Length))
    $r = Install "$work\c" '-ForGame -Play' $port
    $reason = if (Test-Path -LiteralPath "$work\reason.txt") { [IO.File]::ReadAllText("$work\reason.txt") }
    Check ($r.Code -eq 1 -and $reason -match 'python\.zip' -and -not ($reason -match 'script|-Dir|in the app')) 'a failure leaves its reason, in words for a player' "$reason`n$($r.All)"
    Check (-not (Test-Path -LiteralPath "$work\fetched.txt")) 'and the bar counts for nothing' $r.All
} finally {
    try { [SlowServer]::Stop() } catch {}
    for ($i = 0; $i -lt 20 -and (Test-Path -LiteralPath $work); ++$i) { try { [IO.Directory]::Delete($work, $true) } catch { Start-Sleep -Milliseconds 250 } }
}
foreach ($fault in [SlowServer]::Faults) { Write-Host "     the made-up server: $fault" }  # a client that left early is none of ours
Write-Host "portable for a game: $failed failed"
if ($failed) { exit 1 }
