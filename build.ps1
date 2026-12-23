# Builds beast.exe into .\bin using the WinLibs MinGW-w64 GCC toolchain and SDL2.
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$sdl  = Join-Path $root "third_party\SDL2-2.32.10\x86_64-w64-mingw32"
$bin  = Join-Path $root "bin"

# Use the HERO project's copy of SDL2 if it is there, otherwise fetch it on the first build.
$hero = Join-Path $root "..\port_HERO\third_party\SDL2-2.32.10\x86_64-w64-mingw32"
if (-not (Test-Path $sdl) -and (Test-Path $hero)) { $sdl = (Resolve-Path $hero).Path }
if (-not (Test-Path $sdl)) {
    $tp  = Join-Path $root "third_party"
    $tgz = Join-Path $tp "sdl2.tar.gz"
    New-Item -ItemType Directory -Force $tp | Out-Null
    Write-Host "Downloading SDL2 2.32.10..."
    Invoke-WebRequest "https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-mingw.tar.gz" -OutFile $tgz
    tar -xzf $tgz -C $tp
    Remove-Item $tgz
}

$gpp = (Get-Command g++ -ErrorAction SilentlyContinue).Source
if (-not $gpp) {
    $gpp = Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\BrechtSanders.WinLibs*\mingw64\bin\g++.exe" |
           Select-Object -First 1 -ExpandProperty FullName
}
if (-not $gpp) { throw "g++ not found. Install it with: winget install BrechtSanders.WinLibs.POSIX.UCRT" }

New-Item -ItemType Directory -Force $bin | Out-Null
$src = Get-ChildItem (Join-Path $root "src\*.cpp") | ForEach-Object { $_.FullName }

& $gpp -std=c++17 -O2 -Wall -Wextra -Wno-deprecated-declarations `
    -I"$sdl\include\SDL2" @src `
    -L"$sdl\lib" -lmingw32 -lSDL2main "$sdl\lib\libSDL2.dll.a" `
    -static -mwindows `
    -o (Join-Path $bin "beast.exe")
if ($LASTEXITCODE -ne 0) { throw "build failed" }

Copy-Item "$sdl\bin\SDL2.dll" $bin -Force
Copy-Item (Join-Path $root "assets\presents.jpg") $bin -Force
Write-Host "Built $bin\beast.exe"
