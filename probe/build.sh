#!/bin/bash
set -e; cd "$(dirname "$0")/.."
W="$(wslpath "$(cd /mnt/c && cmd.exe /c 'echo %TEMP%' 2>/dev/null | tr -d '\r')")/dirt_town_concrete_probe"; rm -rf "$W"; mkdir -p "$W/probe"; cp -r src third_party "$W/"; cp -r probe/src "$W/probe/"
cat > "$W/b.bat" <<'B'
@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
cl /nologo /MP /O2 /MT /EHsc /std:c++20 /utf-8 /W4 /DNDEBUG /DNOMINMAX /DWIN32_LEAN_AND_MEAN /external:W0 /external:I third_party\modloader probe\src\*.cpp src\game\*.cpp /LD /Fe:concrete_probe.dll /link user32.lib || exit /b 1
B
sed -i 's/$/\r/' "$W/b.bat"; (cd "$W" && cmd.exe /c b.bat); rm -rf probe/out; mkdir -p probe/out/concrete_probe; cp "$W/concrete_probe.dll" probe/out/concrete_probe/
printf 'name = "Concrete probe"\nversion = "0.0.1"\nauthor = "Phelms215"\ndescription = "Throwaway test."\nloader = "4.0"\n' > probe/out/concrete_probe/mod.toml; rm -rf "$W"; ls -l probe/out/concrete_probe
