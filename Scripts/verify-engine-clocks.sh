#!/usr/bin/env bash
# Builds and runs DeepTreeEcho/Integration/Tests/EngineClockPeriods.cpp, which times the real
# cognitive-cycle, Sys6 and OpenCog clocks against the engine stand-ins in StandaloneShim/.
# Not an Unreal build. Exit: 0 if every clock runs at its documented period.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
BIN="$(mktemp)"
trap 'rm -f "$BIN"' EXIT
"${CXX:-g++}" -std=c++17 -O2 -fno-access-control \
    -I StandaloneShim -I Source/DeepTreeEcho -I DeepTreeEcho -I DeepTreeEcho/Integration \
    -I DeepTreeEcho/Sys6 -I DeepTreeEcho/Cognitive \
    -o "$BIN" DeepTreeEcho/Integration/Tests/EngineClockPeriods.cpp
"$BIN"
