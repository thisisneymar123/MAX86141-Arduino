$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$compiler = $env:CXX
if (-not $compiler) {
    $command = Get-Command g++ -ErrorAction SilentlyContinue
    if (-not $command) { $command = Get-Command clang++ -ErrorAction SilentlyContinue }
    if ($command) { $compiler = $command.Source }
}
if (-not $compiler) { throw 'Native C++ compiler not found. Set CXX or install g++/clang++.' }
$compiler = (Resolve-Path -LiteralPath $compiler).Path
# MinGW helper executables and runtime DLLs normally live beside g++.exe.
$env:PATH = (Split-Path -Parent $compiler) + [System.IO.Path]::PathSeparator + $env:PATH
$build = Join-Path ([System.IO.Path]::GetTempPath()) 'max86141-arduino-host-tests'
New-Item -ItemType Directory -Force -Path $build | Out-Null
$output = Join-Path $build 'max86141_tests.exe'
& $compiler -std=gnu++11 -Wall -Wextra -Werror `
    "-I$($PSScriptRoot)\stubs" "-I$repo\src" `
    "$repo\src\MAX86141.cpp" "$PSScriptRoot\test_main.cpp" `
    -o $output
if ($LASTEXITCODE -ne 0) { throw "Compilation failed ($LASTEXITCODE)" }
& $output
if ($LASTEXITCODE -ne 0) { throw "Tests failed ($LASTEXITCODE)" }
