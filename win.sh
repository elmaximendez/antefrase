#!/bin/sh
# Compila el VST3 para Windows desde Linux (Ubuntu: g++-mingw-w64-x86-64-posix)
set -e
cd "$(dirname "$0")"
export CC=x86_64-w64-mingw32-gcc-posix CXX=x86_64-w64-mingw32-g++-posix AR=x86_64-w64-mingw32-gcc-ar-posix STRIP=x86_64-w64-mingw32-strip WINDRES=x86_64-w64-mingw32-windres PKG_CONFIG=false
[ -d ../DPF-win ] || cp -r ../DPF ../DPF-win
make -C ../DPF-win/dgl opengl USE_WEB_VIEW=false -j"$(nproc)"
make DPF_PATH=../DPF-win DPF_BUILD_DIR=/tmp/b_win DPF_TARGET_DIR="$PWD/../bin_win" -j"$(nproc)"
