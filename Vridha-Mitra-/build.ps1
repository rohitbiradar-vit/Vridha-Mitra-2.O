param(
    [switch]$Run,
    [switch]$Test,
    [string]$MySqlDir = ""
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $RepoRoot

function Find-MySqlDir {
    if ($MySqlDir -and (Test-Path $MySqlDir)) {
        return $MySqlDir
    }
    $candidates = @(
        $env:MYSQL_DIR,
        "C:\Program Files\MySQL\MySQL Server 8.0",
        "C:\Program Files\MySQL\MySQL Server 8.4",
        "C:\Program Files\MySQL\MySQL Server 9.0",
        "C:\Program Files\MySQL\MySQL Connector C 6.1"
    )
    foreach ($dir in $candidates) {
        if ($dir -and (Test-Path $dir)) {
            return $dir
        }
    }
    return $null
}

$cl  = Get-Command cl  -ErrorAction SilentlyContinue
$gpp = Get-Command g++ -ErrorAction SilentlyContinue

if ($Test) {
    Write-Host "[BUILD] Compiling HTTP integration tests (C++14)..." -ForegroundColor Cyan
    if ($cl) {
        & cl /nologo /std:c++14 /EHsc /O2 /I"backend\include" "backend\tests\test_server.cpp" /Fe:"vridhamitra_tests.exe" ws2_32.lib
    } elseif ($gpp) {
        & g++ -std=c++14 -O2 -Wall -Wextra -I"backend\include" "backend\tests\test_server.cpp" -lws2_32 -o "vridhamitra_tests.exe"
    } else {
        throw "No C++ compiler (cl.exe or g++.exe) found in PATH."
    }

    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    Write-Host "[TEST] Running integration test suite..." -ForegroundColor Cyan
    & ".\vridhamitra_tests.exe" "$RepoRoot"
    exit $LASTEXITCODE
}

$mysql = Find-MySqlDir

if ($cl) {
    if (-not $mysql -or -not (Test-Path (Join-Path $mysql "include\mysql.h"))) {
        Write-Error "Could not locate MySQL C API headers/libs. Pass -MySqlDir 'C:\Program Files\MySQL\MySQL Server 8.0'."
        exit 1
    }
    Write-Host "[INFO] Compiler: MSVC (cl.exe) | MySQL: $mysql" -ForegroundColor Green
    Write-Host "[BUILD] Compiling vridhamitra_server.exe with native libmysql..." -ForegroundColor Cyan
    & cl /nologo /std:c++14 /EHsc /O2 /W4 `
        /I"backend\include" `
        /I"$mysql\include" `
        "backend\src\main.cpp" `
        /Fe:"vridhamitra_server.exe" `
        /link /LIBPATH:"$mysql\lib" libmysql.lib ws2_32.lib
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    $dllPath = Join-Path $mysql "lib\libmysql.dll"
    if (Test-Path $dllPath) {
        Copy-Item $dllPath -Destination (Join-Path $RepoRoot "libmysql.dll") -Force
        Write-Host "[INFO] Copied libmysql.dll to repository root." -ForegroundColor Green
    }
} elseif ($gpp) {
    $machine = (& g++ -dumpmachine).Trim()
    $gppVer  = (& g++ -dumpversion).Trim()
    $is64BitCompiler = $machine -match "x86_64|amd64|64"
    $mysqlIs64Bit = $mysql -and ($mysql -like "C:\Program Files\*")

    if ($is64BitCompiler -and $mysql -and (Test-Path (Join-Path $mysql "lib\libmysql.lib"))) {
        Write-Host "[INFO] Compiler: g++ $gppVer ($machine, C++14) | MySQL Native C API: $mysql" -ForegroundColor Green
        Write-Host "[BUILD] Compiling vridhamitra_server.exe with native libmysql..." -ForegroundColor Cyan
        & g++ -std=c++14 -O2 -Wall -Wextra `
            -I"backend\include" `
            -I"$mysql\include" `
            "backend\src\main.cpp" `
            -L"$mysql\lib" -lmysql -lws2_32 `
            -o "vridhamitra_server.exe"
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

        $dllPath = Join-Path $mysql "lib\libmysql.dll"
        if (Test-Path $dllPath) {
            Copy-Item $dllPath -Destination (Join-Path $RepoRoot "libmysql.dll") -Force
            Write-Host "[INFO] Copied libmysql.dll to repository root." -ForegroundColor Green
        }
    } else {
        Write-Host "[INFO] Compiler: g++ $gppVer ($machine, C++14)" -ForegroundColor Green
        if ($mysqlIs64Bit -and -not $is64BitCompiler) {
            Write-Host "[INFO] 32-bit MinGW detected with 64-bit MySQL Server -> using MySQL 8.0 CLI Bridge mode." -ForegroundColor Yellow
        }
        Write-Host "[BUILD] Compiling vridhamitra_server.exe (C++14, MySQL CLI Bridge)..." -ForegroundColor Cyan
        & g++ -std=c++14 -O2 -Wall -Wextra -DVRIDHAMITRA_MYSQL_CLI `
            -I"backend\include" `
            "backend\src\main.cpp" `
            -lws2_32 `
            -o "vridhamitra_server.exe"
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
} else {
    Write-Error "No C++ compiler found in PATH. Install MinGW or Visual Studio C++ Build Tools."
    exit 1
}

Write-Host "[OK] Built vridhamitra_server.exe successfully!" -ForegroundColor Green

if ($Run) {
    Write-Host "[RUN] Starting VridhaMitra C++14 Backend Server..." -ForegroundColor Cyan
    & ".\vridhamitra_server.exe"
}
