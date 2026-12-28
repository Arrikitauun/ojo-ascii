#!/bin/sh
# Compila Ojo.exe para Windows x64 desde Linux, macOS o Windows.
# Requisito: pip install ziglang
set -e
cd "$(dirname "$0")/src"
PY=${PYTHON:-python3}
"$PY" -m ziglang rc app.rc app.res
"$PY" -m ziglang cc -target x86_64-windows-gnu -O3 -mcpu=x86_64_v2 -ffast-math -fno-sanitize=all -w -s \
  main.c app.res -o ../Ojo.exe -lgdi32 -luser32 -ldwmapi -lwinmm -lole32 -Wl,--subsystem,windows
rm -f app.res ../Ojo.pdb
