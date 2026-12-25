#!/bin/sh
# Builds dinput8.dll (32-bit) with SDL3 linked in. Linux, needs: git cmake ninja g++-mingw-w64-i686
set -e
cd "$(dirname "$0")"; SRC=$PWD; W=${WORK:-$SRC/build}; mkdir -p "$W"
[ -d "$W/SDL" ] || git clone --depth 1 -b release-3.2.x https://github.com/libsdl-org/SDL.git "$W/SDL"
cmake -S "$W/SDL" -B "$W/sdl" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$SRC/mingw32.cmake" -DCMAKE_BUILD_TYPE=MinSizeRel \
  -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_AUDIO=OFF -DSDL_VIDEO=OFF -DSDL_GPU=OFF \
  -DSDL_RENDER=OFF -DSDL_CAMERA=OFF -DSDL_SENSOR=OFF
cmake --build "$W/sdl"
CC="i686-w64-mingw32-g++ -O2 -msse2 -mfpmath=sse -Wall -static"
L="$W/sdl/libSDL3.a $W/sdl/libSDL_uclibc.a -ldxguid -luser32 -lgdi32 -lwinmm -limm32 -lole32 -loleaut32 -lversion -luuid -ladvapi32 -lsetupapi -lshell32 -lcfgmgr32 -lhid"
$CC -shared -s -o "$W/dinput8.dll" dinput8.cpp dinput8.def -I"$W/SDL/include" $L
# Test build: simulated pad (-DFAKE_PAD) + small DirectInput reader
mkdir -p "$W/fake"
$CC -DFAKE_PAD -shared -s -o "$W/fake/dinput8.dll" dinput8.cpp dinput8.def -I"$W/SDL/include" $L
$CC -o "$W/fake/test.exe" test.cpp -ldinput8 -ldxguid -luser32 -ld3d9 -ld3dx9_32
