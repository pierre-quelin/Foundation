[CmdletBinding()]
param(
    [switch]$Apply,
    [string]$BuildDir,
    [string]$Checks,
    [string[]]$Targets
)

$ErrorActionPreference = "Stop"
$RootDir = Split-Path -Parent $PSScriptRoot

$clangTidy = Get-Command clang-tidy -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source
if (-not $clangTidy) {
    $msys = if ($env:MSYS2_ROOT) { $env:MSYS2_ROOT } else { "C:\msys64" }
    foreach ($candidate in @(
        (Join-Path $msys "ucrt64\bin\clang-tidy.exe"),
        "$env:ProgramFiles\LLVM\bin\clang-tidy.exe",
        "${env:ProgramFiles(x86)}\LLVM\bin\clang-tidy.exe"
    )) {
        if ($candidate -and (Test-Path $candidate)) { $clangTidy = $candidate; break }
    }
}
if (-not $clangTidy) { throw "clang-tidy.exe not found in PATH, MSYS2 or LLVM." }

$dbDir = $null
if ($BuildDir -and (Test-Path (Join-Path $BuildDir "compile_commands.json"))) {
    $dbDir = (Resolve-Path $BuildDir).Path
} else {
    $found = Get-ChildItem -Path (Join-Path $RootDir "build") -Filter "compile_commands.json" -Recurse -Depth 2 -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($found) { $dbDir = $found.Directory.FullName }
}
if (-not $dbDir) {
    throw "compile_commands.json not found under build\. Configure CMake with -DCMAKE_EXPORT_COMPILE_COMMANDS=ON or pass -BuildDir."
}

$compDb = Get-Content -Path (Join-Path $dbDir "compile_commands.json") -Raw

if (-not $Targets -or $Targets.Count -eq 0) {
    $Targets = @((Join-Path $RootDir "src"))
}

$files = foreach ($t in $Targets) {
    if (Test-Path $t -PathType Container) {
        Get-ChildItem -Path $t -Include *.cpp, *.cxx, *.cc -Recurse |
            Where-Object { $_.FullName -notmatch '\\generated\\' }
    } elseif (Test-Path $t -PathType Leaf) {
        Get-Item $t
    }
}

$tidyArgs = @("-p", $dbDir, "--quiet")
if ($Checks) { $tidyArgs += "--checks=$Checks" }
if ($Apply) { $tidyArgs += "--fix" }

$count = 0
$failed = $false
foreach ($f in $files) {
    $norm = $f.FullName -replace '\\', '/'
    if ($compDb -notmatch [regex]::Escape($f.FullName) -and $compDb -notmatch [regex]::Escape($norm)) {
        continue
    }
    $count++
    $out = & $clangTidy @tidyArgs $f.FullName 2>$null
    if ($out) {
        Write-Host "[DIFF] $($f.FullName)"
        $out | Write-Host
        $failed = $true
    }
}

Write-Host "[INFO] Checked/updated $count files (db: $dbDir)."
if ($failed) { exit 1 }
