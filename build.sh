#!/bin/bash
# Builds build/concrete with the Visual Studio 2022 Build Tools, from WSL. "./build.sh zip" also packs the download.
# "./build.sh install" also copies it into the game: set DIRT_TOWN to the game's folder.
set -e; cd "$(dirname "$0")"
TEMP_WIN=$(cd /mnt/c && cmd.exe /c 'echo %TEMP%' 2>/dev/null | tr -d '\r'); W="$(wslpath "$TEMP_WIN")/dirt_town_concrete_build"
rm -rf "$W"; mkdir -p "$W"; cp -r src sdk third_party "$W/"
cat > "$W/b.bat" <<'B'
@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
set FLAGS=/nologo /MP /O2 /MT /EHsc /std:c++20 /utf-8 /W4 /DNDEBUG /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DUNICODE /D_UNICODE /external:W0 /external:I third_party\modloader
mkdir o m e
cl %FLAGS% /c /Fom\ src\mix\*.cpp || exit /b 1
cl %FLAGS% /Foo\ src\*.cpp src\game\*.cpp m\*.obj /LD /Fe:concrete.dll /link /Brepro user32.lib || exit /b 1
cl %FLAGS% /Isdk /Foe\ sdk\example\example.cpp /LD /Fe:concrete_example.dll /link /Brepro user32.lib || exit /b 1
B
sed -i 's/$/\r/' "$W/b.bat"; (cd "$W" && cmd.exe /c b.bat) || { echo "the build failed"; exit 1; }
rm -rf build; mkdir -p build/concrete build/concrete_example
# every file here also lies over the game's own of that name, for the loader: so none has a name another mod may use
cp -r "$W/concrete.dll" mod/*.toml mod/contracts build/concrete/; mkdir build/concrete/concrete_licenses; cp LICENSE THIRD_PARTY.md build/concrete/concrete_licenses/
cp "$W/concrete_example.dll" sdk/example/mod.toml build/concrete_example/
# The loader takes a folder with "official" in it for items alone and leaves its .dll out, so the items have a folder of their own
python3 tools/models.py build/concrete/concrete_models build/concrete_asphalt_items/official/concrete_asphalt
[ -d mod/items ] && cp -r mod/items/. build/concrete_asphalt_items/official/concrete_asphalt/
sed -e 's/^name = .*/name = "Concrete \& Asphalt, station items"/' -e 's/^description = .*/description = "The boards, tools, mixers, the paver and the grinder at the station. Belongs to Concrete \& Asphalt."/' -e '/^requires/d' -e '/^events/,$d' mod/mod.toml > build/concrete_asphalt_items/mod.toml
! grep -hE '^id = ".*_[0-9]+"' build/concrete_asphalt_items/official/concrete_asphalt/mod.toml || { echo "the game refuses items whose name ends in _ and digits"; exit 1; }
[ "$(grep -c '^\[\[item\]\]' "build/concrete_asphalt_items/official/concrete_asphalt/mod.toml")" -le 32 ] || { echo "the game takes 32 items in one pack: split it with shared/tools/packs.py"; exit 1; }
python3 - <<'P'
import glob, sys, tomllib      # one number out of its range and the game leaves out the whole pack, with a line in its own log only
bad = [(f, r['name'], r['rate_deg']) for f in glob.glob('build/concrete_asphalt_items/official/*/*.toml')
       for r in tomllib.load(open(f, 'rb')).get('ram', []) if not .1 <= r.get('rate_deg', 1) <= 360]
for f in glob.glob('build/concrete_asphalt_items/official/*/*.toml'):
    t = tomllib.load(open(f, 'rb')); names = [r['name'] for k in ('control', 'ram', 'pump', 'engine', 'light') for r in (t.get(k, []) if isinstance(t.get(k, []), list) else [t[k]]) if 'name' in r]
    twice = sorted({n for n in names if names.count(n) > 1})
    pumps = {r['name'] for r in t.get('pump', [])}; lost = [r['pump'] for r in t.get('pump_voice', []) + t.get('ram', []) if r.get('pump', 'hand') not in pumps | {'hand'}]
    if lost: sys.exit('the game refuses %s: no such pump: %s' % (f, lost))
    if twice: sys.exit('the game refuses %s: two units have the same name: %s' % (f, twice))
sys.exit('the game refuses a ram that turns slower than 0.1 or faster than 360 degrees a second: %s' % bad if bad else 0)
P
rm -rf "$W"; echo "built build/concrete"
if [ "$1" = zip ]; then      # the download: build/ConcreteAsphalt-<version>.zip
  python3 - <<'P'
import os, tomllib, zipfile
out = 'build/ConcreteAsphalt-%s.zip' % tomllib.load(open('mod/mod.toml', 'rb'))['version']
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for part in ('build/concrete', 'build/concrete_asphalt_items'):
        for d, _, files in sorted(os.walk(part)):
            for f in sorted(files): z.write(os.path.join(d, f), os.path.relpath(os.path.join(d, f), 'build'))
print('packed', out)
P
fi
if [ "$1" = install ]; then
  : "${DIRT_TOWN:?set DIRT_TOWN to the folder of the game}"
  rm -rf "$DIRT_TOWN/mods/concrete" "$DIRT_TOWN/mods/concrete_asphalt_items"; cp -r build/concrete build/concrete_asphalt_items "$DIRT_TOWN/mods/"; echo "installed into the game"
fi
