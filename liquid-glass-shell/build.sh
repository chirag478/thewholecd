#!/usr/bin/env bash
# Cross-compile on Linux/macOS/WSL with MinGW-w64. On Windows use build.bat.
set -euo pipefail
cd "$(dirname "$0")"
OUT="${1:-build}"
mkdir -p "$OUT"
CXX="${CXX:-x86_64-w64-mingw32-g++-posix}"
FLAGS=(-std=c++17 -O2 -Wall -Wextra -Wno-cast-function-type -Wno-missing-field-initializers -Wno-unknown-pragmas -municode -DNOMINMAX -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00)
"${RC:-x86_64-w64-mingw32-windres}" -I res res/app.rc -O coff -o "$OUT/app.res"
pids=()
for f in src/*.cpp; do "$CXX" "${FLAGS[@]}" -c "$f" -o "$OUT/$(basename "${f%.cpp}").o" & pids+=($!); done
for p in "${pids[@]}"; do wait "$p"; done
"$CXX" -municode -mwindows -static -s "$OUT"/*.o "$OUT/app.res" -o "$OUT/LiquidGlassShell.exe" \
  -ld3d11 -ldxgi -ld2d1 -ldwrite -ldcomp -ld3dcompiler_47 -lwindowscodecs -ldwmapi -lshell32 -lshlwapi -lpropsys \
  -lole32 -loleaut32 -luuid -lwbemuuid -lwininet -lversion -lwinmm -lgdi32 -luser32 -ladvapi32
echo "Built $OUT/LiquidGlassShell.exe"
