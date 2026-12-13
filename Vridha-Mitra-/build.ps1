param(
    [switch]$Run,
    [switch]$Test
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $RepoRoot

$CommonSources = @(
    "backend\src\crypto.cpp",
    "backend\src\file_manager.cpp",
    "backend\src\veteran_manager.cpp",
    "backend\src\family_manager.cpp",
    "backend\src\auth_manager.cpp",
    "backend\src\dashboard_manager.cpp",
    "backend\src\token_manager.cpp",
    "backend\src\emergency_link_manager.cpp",
    "backend\src\dsa\linked_list.cpp",
    "backend\src\dsa\queue.cpp",
    "backend\src\dsa\stack.cpp",
    "backend\src\dsa\tree.cpp",
    "backend\src\dsa\graph.cpp",
    "backend\src\dsa\algorithms.cpp"
)

$cl  = Get-Command cl  -ErrorAction SilentlyContinue
$gpp = Get-Command g++ -ErrorAction SilentlyContinue

if ($Test) {
    Write-Host "[BUILD] Compiling Phase 1 OOP & File-Handling Integration Tests (C++14)..." -ForegroundColor Cyan
    if ($cl) {
        & cl /nologo /std:c++14 /EHsc /O2 /I"backend\include" "backend\tests\test_server.cpp" @CommonSources /Fe:"vridhamitra_tests.exe" ws2_32.lib advapi32.lib
    } elseif ($gpp) {
        & g++ -std=c++14 -O2 -Wall -Wextra -I"backend\include" "backend\tests\test_server.cpp" @CommonSources -lws2_32 -ladvapi32 -o "vridhamitra_tests.exe"
    } else {
        throw "No C++ compiler (cl.exe or g++.exe) found in PATH."
    }

    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    Write-Host "[TEST] Running Phase 1 integration & file-handling test suite..." -ForegroundColor Cyan
    & ".\vridhamitra_tests.exe" "$RepoRoot"
    exit $LASTEXITCODE
}

Write-Host "[BUILD] Compiling vridhamitra_server.exe (C++14 OOP + File Handling, No MySQL)..." -ForegroundColor Cyan

if ($cl) {
    & cl /nologo /std:c++14 /EHsc /O2 /W4 `
        /I"backend\include" `
        "backend\src\main.cpp" @CommonSources `
        /Fe:"vridhamitra_server.exe" `
        /link ws2_32.lib advapi32.lib
} elseif ($gpp) {
    $gppVer = (& g++ -dumpversion).Trim()
    $machine = (& g++ -dumpmachine).Trim()
    Write-Host "[INFO] Compiler: g++ $gppVer ($machine, C++14)" -ForegroundColor Green
    & g++ -std=c++14 -O2 -Wall -Wextra `
        -I"backend\include" `
        "backend\src\main.cpp" @CommonSources `
        -lws2_32 -ladvapi32 `
        -o "vridhamitra_server.exe"
} else {
    Write-Error "No C++ compiler found in PATH. Install MinGW or Visual Studio C++ Build Tools."
    exit 1
}

if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host "[OK] Built vridhamitra_server.exe successfully (No MySQL required)!" -ForegroundColor Green

if ($Run) {
    Write-Host "[RUN] Starting VridhaMitra Phase 1 C++14 Backend Server..." -ForegroundColor Cyan
    & ".\vridhamitra_server.exe"
}
