param(
    [string]$Root = (Split-Path -Parent $PSScriptRoot),
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path $Root).Path

# Standalone license/notice files to delete (everything except root LICENSE)
$LicenseFileRegex = '^(LICENSE|LICENCE|COPYING|NOTICE|NOTICES)(\..*|-.*)?$'

# Binary / non-text extensions to skip
$SkipExtensions = @(
    '.png', '.jpg', '.jpeg', '.gif', '.ico', '.icns', '.bmp', '.webp',
    '.ttf', '.otf', '.woff', '.woff2',
    '.exe', '.dll', '.lib', '.a', '.o', '.obj', '.so', '.dylib', '.pdb',
    '.bin', '.dat', '.chd', '.iso', '.zip', '.7z', '.gz', '.tar', '.xz',
    '.pdf', '.elf', '.irx'
)

# Files to skip (self, root LICENSE, base64 fixture data)
$SkipRelPaths = @(
    'LICENSE',
    'scripts\clean_licenses.ps1',
    'tests\chd_fixtures.py'
)

# Line-level license/copyright detection (avoids compiler flags like __GNUC__, gnu++20, [[gnu::...]], -gnu)
$LicenseLineRegex = [regex]::new(
    '(?i)(' +
    'spdx-license-identifier|spdx-filecopyrighttext|' +
    '\bcopyright\b|' +
    '\ball rights reserved\b|' +
    '\bgpl-?[23](\.0)?(\+|[- ]or[- ]later)?\b|' +
    '\blgpl\b|\bagpl\b|' +
    '\bgnu\s+(general|lesser|affero)\s+public|' +
    '\bbsd[- ][23][- ]clause\b|' +
    '\bapache\s+license\b|' +
    '\bboost\s+software\s+license\b|' +
    '\bmit\s+license\b|' +
    '\bisc\s+license\b|' +
    '\bmozilla\s+public\s+license\b|' +
    '\blicensed\s+under\b|' +
    '\bsee\s+accompanying\s+file\s+license|' +
    'for the license information refer to|' +
    'source licenses\.\s*see license|' +
    'in all copies or substantial portions|' +
    'authors or copyright holders|' +
    'out of or in connection with the software|' +
    'http://www\.gnu\.org/licenses|https://www\.gnu\.org/licenses|' +
    'http://www\.apache\.org/licenses|https://www\.apache\.org/licenses|' +
    'http://www\.boost\.org/LICENSE|https://www\.boost\.org/LICENSE|' +
    '^\s*(//|#)\s*license\s*$|' +
    '^\s*(//|#)\s*(license|licence)\s*:' +
    ')'
)

# Start of multi-line license/warranty boilerplate inside a comment block
$BoilerplateStartRegex = [regex]::new(
    '(?i)(' +
    'permission is hereby granted|' +
    'redistribution and use in source and binary forms|' +
    'this program is free software|' +
    'this library is free software|' +
    'you can redistribute it and/or modify|' +
    'you may not use this file except in compliance|' +
    'the software is provided "as is"|' +
    'this software is provided by|' +
    'in no event shall the authors|' +
    'in no event shall the copyright|' +
    'unless required by applicable law' +
    ')'
)

# Block comment /* ... */ license detection
$BlockLicenseRegex = [regex]::new(
    '(?i)(' +
    'copyright|spdx-license-identifier|spdx-filecopyrighttext|' +
    'all rights reserved|permission is hereby granted|' +
    'redistribution and use|gnu general public|gnu lesser general|' +
    'gpl-?[23]|lgpl|apache license|boost software license|' +
    'mit license|isc license|bsd[- ][23][- ]clause|' +
    'the software is provided "as is"|this software is provided by|' +
    'licensed under the' +
    ')'
)

$CStyleExts = @('.c', '.cc', '.cpp', '.cxx', '.h', '.hh', '.hpp', '.hxx', '.inl', '.inc', '.fx', '.hlsl', '.glsl', '.wgsl', '.vert', '.frag', '.comp', '.js', '.ts', '.css')
$HashStyleExts = @('.py', '.cmake', '.sh', '.ps1', '.psm1', '.psd1', '.yml', '.yaml', '.toml', '.ini', '.cfg', '.txt', '')

function Remove-CommentLineBlocks {
    param(
        [string]$Text,
        [string]$PrefixRegex,
        [string]$EmptyCommentRegex
    )

    $newline = if ($Text.Contains("`r`n")) { "`r`n" } else { "`n" }
    $lines = $Text -split "\r?\n", -1
    $out = New-Object System.Collections.Generic.List[string]
    $changed = $false
    $i = 0

    while ($i -lt $lines.Count) {
        if ($lines[$i] -match $PrefixRegex) {
            # Collect contiguous comment block
            $blockStart = $i
            $block = New-Object System.Collections.Generic.List[string]
            while ($i -lt $lines.Count -and $lines[$i] -match $PrefixRegex) {
                $block.Add($lines[$i])
                $i++
            }

            $removeFlags = New-Object bool[] $block.Count
            $inBoilerplate = $false

            for ($j = 0; $j -lt $block.Count; $j++) {
                $line = $block[$j]
                if ($BoilerplateStartRegex.IsMatch($line)) {
                    $inBoilerplate = $true
                }
                if ($inBoilerplate) {
                    $removeFlags[$j] = $true
                    # End boilerplate on empty comment line if next line doesn't look like continuation
                    if ($line -match $EmptyCommentRegex) {
                        $inBoilerplate = $false
                    }
                    continue
                }
                if ($LicenseLineRegex.IsMatch($line)) {
                    $removeFlags[$j] = $true
                }
            }

            $anyRemoved = $false
            for ($j = 0; $j -lt $block.Count; $j++) {
                if ($removeFlags[$j]) { $anyRemoved = $true; break }
            }

            if (-not $anyRemoved) {
                foreach ($b in $block) { $out.Add($b) }
            } else {
                $changed = $true
                $kept = New-Object System.Collections.Generic.List[string]
                for ($j = 0; $j -lt $block.Count; $j++) {
                    if (-not $removeFlags[$j]) {
                        $kept.Add($block[$j])
                    }
                }
                # Trim leading/trailing empty comment lines left behind
                while ($kept.Count -gt 0 -and $kept[0] -match $EmptyCommentRegex) {
                    $kept.RemoveAt(0)
                }
                while ($kept.Count -gt 0 -and $kept[$kept.Count - 1] -match $EmptyCommentRegex) {
                    $kept.RemoveAt($kept.Count - 1)
                }
                foreach ($k in $kept) { $out.Add($k) }
            }
        } else {
            $out.Add($lines[$i])
            $i++
        }
    }

    if (-not $changed) { return $null }

    # Collapse leading blank lines at very top of file if we removed a top header
    while ($out.Count -gt 0 -and $out[0] -eq '') {
        $out.RemoveAt(0)
    }

    return ($out -join $newline)
}

$deletedFiles = New-Object System.Collections.Generic.List[string]
$modifiedFiles = New-Object System.Collections.Generic.List[string]

$allFiles = Get-ChildItem -Path $Root -Recurse -File
foreach ($f in $allFiles) {
    $rel = $f.FullName.Substring($Root.Length + 1)

    if ($SkipRelPaths -contains $rel) {
        continue
    }

    # 1. Delete standalone license/notice files outside root
    if ($f.Name -match $LicenseFileRegex) {
        $deletedFiles.Add($rel)
        if (-not $DryRun) {
            Remove-Item -LiteralPath $f.FullName -Force
        }
        continue
    }

    if ($SkipExtensions -contains $f.Extension.ToLowerInvariant()) {
        continue
    }

    $orig = [System.IO.File]::ReadAllText($f.FullName)
    $text = $orig
    $ext = $f.Extension.ToLowerInvariant()

    # 2. Remove C-style /* ... */ license blocks
    if ($CStyleExts -contains $ext) {
        $text = [regex]::Replace($text, '(?s)[ \t]*/\*.*?\*/[ \t]*\r?\n?', {
            param($m)
            if ($BlockLicenseRegex.IsMatch($m.Value)) {
                return ''
            }
            return $m.Value
        })

        $res = Remove-CommentLineBlocks -Text $text -PrefixRegex '^\s*//' -EmptyCommentRegex '^\s*//\s*[-=*]*\s*$'
        if ($null -ne $res) { $text = $res }
    }

    # 3. Remove # comment license blocks (Python, CMake, Shell, PowerShell, etc.)
    if ($HashStyleExts -contains $ext -or $f.Name -eq 'CMakeLists.txt') {
        $res = Remove-CommentLineBlocks -Text $text -PrefixRegex '^\s*#' -EmptyCommentRegex '^\s*#\s*[-=*]*\s*$'
        if ($null -ne $res) { $text = $res }
    }

    # 4. Python docstrings mentioning GPL/license
    if ($ext -eq '.py') {
        $text = [regex]::Replace($text, '(?m)^[ \t]*Part of ps2-native-recomp,\s*GPL-3\.0-or-later\.\s*', '')
    }

    # 5. Specific UI & Docs strings
    switch ($rel) {
        'host\quickmenu.cpp' {
            $text = $text.Replace('"Free software, GPL-3.0-or-later, no warranty"', '"MIT License"')
        }
        'app\app.ps1' {
            $text = $text.Replace('Free software, GPL-3.0-or-later, no warranty. ', 'MIT License. ')
        }
        'README.md' {
            $text = $text.Replace(' (BSD 2-clause, notice in' + "`r`n" + '`runtime/src/ipu/NOTICE`)', '')
            $text = $text.Replace(' (BSD 2-clause, notice in' + "`n" + '`runtime/src/ipu/NOTICE`)', '')
        }
        'docs\local_pnach.md' {
            $text = [regex]::Replace($text, '(?s)\r?\n## License Notes\r?\n.*$', '')
        }
        'docs\texture_replacement.md' {
            $text = $text.Replace('## Modules & Licenses', '## Modules')
            $text = [regex]::Replace($text, '(?m)\s*\|\s*(License|---|GPL-3\.0-or-later[^|]*|BSD-2-Clause)\s*\|$', ' |')
        }
    }

    if ($text -ne $orig) {
        $modifiedFiles.Add($rel)
        if (-not $DryRun) {
            [System.IO.File]::WriteAllText($f.FullName, $text, [System.Text.UTF8Encoding]::new($false))
        }
    }
}

$mode = if ($DryRun) { '[DRY RUN]' } else { '[APPLIED]' }
Write-Host "$mode Deleted license/notice files: $($deletedFiles.Count)"
$deletedFiles | ForEach-Object { Write-Host "  DEL: $_" }
Write-Host "$mode Modified files: $($modifiedFiles.Count)"
$modifiedFiles | Select-Object -First 30 | ForEach-Object { Write-Host "  MOD: $_" }
if ($modifiedFiles.Count -gt 30) {
    Write-Host "  ... and $($modifiedFiles.Count - 30) more"
}
