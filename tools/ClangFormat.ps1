[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"
$RootDir = Split-Path -Parent $PSScriptRoot

$clangFormat = Get-Command clang-format -ErrorAction SilentlyContinue
if (-not $clangFormat) {
    $msys = if ($env:MSYS2_ROOT) { $env:MSYS2_ROOT } else { "C:\msys64" }
    foreach ($candidate in @(
        (Join-Path $msys "ucrt64\bin\clang-format.exe"),
        "$env:ProgramFiles\LLVM\bin\clang-format.exe",
        "${env:ProgramFiles(x86)}\LLVM\bin\clang-format.exe"
    )) {
        if ($candidate -and (Test-Path $candidate)) { $clangFormat = $candidate; break }
    }
}
if (-not $clangFormat) { throw "clang-format.exe not found in PATH, MSYS2 or LLVM." }

$files = Get-ChildItem -Path (Join-Path $RootDir "src"), (Join-Path $RootDir "tests") -Include *.cpp, *.hpp, *.h -Recurse |
    Where-Object { $_.FullName -notmatch '\\generated\\' }

foreach ($f in $files) {
    & $clangFormat -i $f.FullName
    if ($LASTEXITCODE -ne 0) { throw "clang-format failed on $($f.FullName)" }
}

Write-Host "[INFO] Formatted $($files.Count) files."
