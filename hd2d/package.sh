#!/bin/sh
# Makes the package for players of this system, in release/: an app on a Mac, else a folder. GitHub runs it for every system, see
# .github/workflows/packages.yaml. SDL and Python come along, so nobody has to install anything.
# No game data goes in there: the ROM, zelda3_assets.dat, saved games and pictures of the game stay out, the files are checked at the end.
# Needs a C++ compiler, make, cmake, curl and Python 3. On Windows it runs in MSYS2.
set -e
cd "$(dirname "$0")/.."
sdl=2.32.10
sum=5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
cpu=$(uname -m)
exe=
case "$(uname -s)" in
  Darwin) system=macOS; [ "$cpu" = arm64 ] && cpu=arm64 || cpu=x86_64; export MACOSX_DEPLOYMENT_TARGET=11.0;;
  Linux) system=Linux;;
  *) system=Windows; exe=.exe;;
esac
name="Zelda3-HD2D-$system-$cpu"  # launchers find the right one by these words
work=$PWD/release/work
out=$PWD/release/$name
[ -e "$out" ] && { echo "$out exists already. Move it away first."; exit 1; }
mkdir -p "$work" "$out"
native() { if [ $system = Windows ]; then cygpath -m "$1"; else echo "$1"; fi; }

# SDL becomes a part of the program
if [ ! -x "$work/sdl/bin/sdl2-config" ]; then
  curl -fsSL -o "$work/sdl.tar.gz" "https://github.com/libsdl-org/SDL/releases/download/release-$sdl/SDL2-$sdl.tar.gz"
  if [ $system = macOS ]; then shasum -a 256 "$work/sdl.tar.gz"; else sha256sum "$work/sdl.tar.gz"; fi | grep -q "$sum" || { echo "This is not SDL $sdl."; exit 1; }
  tar xzf "$work/sdl.tar.gz" -C "$work"
  make=
  [ $system = Windows ] && make='-G Ninja'
  cmake -S "$work/SDL2-$sdl" -B "$work/sdl-build" $make -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$(native "$work/sdl")" -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF >"$work/sdl.log"
  cmake --build "$work/sdl-build" --parallel 4 >>"$work/sdl.log"
  cmake --install "$work/sdl-build" >>"$work/sdl.log"
fi
export PATH="$work/sdl/bin:$PATH"

# The game, from a copy of the source: what lies around here has been made with other options
rm -rf "$work/src"
mkdir -p "$work/src"
git ls-files Makefile src snes hd2d third_party | tar cf - -T - | tar xf - -C "$work/src"
echo "#define ZELDA3_VERSION \"${VERSION:-0}\"" >"$work/src/src/version.h"  # for the crash report
case $system in
  macOS) libs="$(sdl2-config --static-libs)";;
  Linux) libs="-static-libstdc++ -static-libgcc $(sdl2-config --static-libs)";;
  Windows) libs="-static $(sdl2-config --static-libs)";;
esac
make -C "$work/src" -j4 SDLFLAGS="$libs" zelda3

# The program for the first start: Python, two libraries and the tools, all in one
python=${PYTHON:-python3}
command -v "$python" >/dev/null || python=python
[ -d "$work/venv" ] || "$python" -m venv "$(native "$work/venv")"
bin=$work/venv/bin
[ $system = Windows ] && bin=$work/venv/Scripts
"$bin/python" -m pip install -q --disable-pip-version-check pyinstaller Pillow PyYAML
rm -rf "$work/tools"
mkdir -p "$work/tools/assets" "$work/tools/other"
cp assets/*.py assets/palette_usage.bin "$work/tools/assets/"  # the last one is a list made by the people of zelda3
cp other/3x5_font.png "$work/tools/other/"
tools=$(native "$work/tools")
MSYS2_ARG_CONV_EXCL='*' "$bin/python" -m PyInstaller --noconfirm --log-level WARN --console --name prepare --python-option "X utf8" \
  --distpath "$(native "$work/dist")" --workpath "$(native "$work/py")" --specpath "$(native "$work")" \
  --add-data "$tools/assets:assets" --add-data "$tools/other:other" --hidden-import PIL.Image --hidden-import PIL.PngImagePlugin --hidden-import yaml \
  --hidden-import argparse --hidden-import array --hidden-import ast --hidden-import hashlib --hidden-import heapq --hidden-import runpy --hidden-import struct \
  "$(native "$PWD/hd2d/prepare.py")"

if [ $system = macOS ]; then
  app="$out/Zelda 3 HD-2D.app/Contents"
  files=$app/Resources
  mkdir -p "$app/MacOS" "$files"
  cp "$work/src/zelda3" "$app/MacOS/"
  strip -x "$app/MacOS/zelda3"
  "$bin/python" -c "import sys; from PIL import Image; Image.open(sys.argv[1]).convert('RGBA').resize((512, 512), Image.NEAREST).save(sys.argv[2])" src/platform/win32/triforce.ico "$files/zelda3.icns"
  cat >"$app/Info.plist" <<END
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>zelda3</string>
<key>CFBundleIconFile</key><string>zelda3</string>
<key>CFBundleIdentifier</key><string>io.github.promptnpray.zelda3-hd2d</string>
<key>CFBundleName</key><string>Zelda 3 HD-2D</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>${VERSION:-0}</string>
<key>CFBundleVersion</key><string>${VERSION:-0}</string>
<key>LSMinimumSystemVersion</key><string>$MACOSX_DEPLOYMENT_TARGET</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
END
else
  files=$out
  mkdir -p "$out/saves" "$out/msu"
  cp "$work/src/zelda3$exe" "$out/"
  [ $system = Windows ] || strip "$out/zelda3"  # on Windows the names stay, to read crash reports
fi
cp -R "$work/dist/prepare" "$files/prepare"
cp zelda3.ini "$files/"
[ $system = macOS ] && codesign -f -s - "$out/Zelda 3 HD-2D.app"
sed -e '/^## Before and after/,/^<\/details>/d' -e '/#before-and-after/d' -e '/<img src="docs/d' README.md >"$out/README.md"  # without the pictures of the game
cp hd2d/README.md "$out/LIESMICH.md"  # the short German guide
cp LICENSE.txt "$out/"
cp recomplauncher.json "$out/"  # how RecompLauncher sets the game up and starts it
cp "$work/SDL2-$sdl/LICENSE.txt" "$out/LICENSE-SDL.txt"

bad=$(find "$out" -type f \( -iname '*.sfc' -o -iname '*.smc' -o -name 'zelda3_assets*' -o -name 'zelda3_language*' -o -name '*.sav' -o -name '*.bps' -o -name '*.ppm' -o -name '*.pcm' -o -name '*.brr' -o -name '*.spc' -o -name '*.yaml' \))
[ -z "$bad" ] || { echo "GAME DATA IN THE PACKAGE:"; echo "$bad"; exit 1; }
cd release
case $system in
  macOS) ditto -c -k --keepParent "$name" "$name.zip";;
  Linux) tar czf "$name.tar.gz" "$name";;
  Windows) "$bin/python" -m zipfile -c "$name.zip" "$name";;
esac
ls -l "$name".*
