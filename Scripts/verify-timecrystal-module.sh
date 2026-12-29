#!/usr/bin/env bash
# =============================================================================
# verify-timecrystal-module.sh
# Standalone checks for the engine-module side of the time crystal neuron.
#
#   - TimeCrystalNeuronComponent.cpp compiles against the UE stand-ins in StandaloneShim/.
#     This catches syntax errors, missing includes and API drift between the component and the
#     engine-independent core in DeepTreeEcho/TimeCrystal/. It is NOT a UnrealBuildTool/UHT
#     build: reflection, linking and real engine headers are not exercised.
#   - TimeCrystalNeuronData.h is exactly what Model/dte_tcn.json generates, so neither has been
#     edited by hand.
#
# The core's behaviour is tested by DeepTreeEcho/TimeCrystal/Tests/StandaloneTimeCrystalNeuron.cpp,
# which DeepTreeEcho/Tests/run_all.sh picks up.
#
# Usage: ./Scripts/verify-timecrystal-module.sh      Exit: 0 if all pass, 1 otherwise.
# =============================================================================
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

CXX="${CXX:-g++}"
FLAGS=(-std=c++17 -fsyntax-only -I StandaloneShim -I Source/DeepTreeEcho -I DeepTreeEcho -I DeepTreeEcho/TimeCrystal)
ERR="$(mktemp)"
trap 'rm -f "$ERR"' EXIT

PASS=0
FAIL=0
for f in Source/DeepTreeEcho/TimeCrystalNeuronComponent.cpp; do
    if "$CXX" "${FLAGS[@]}" "$f" 2>"$ERR"; then
        printf 'OK   %s\n' "$(basename "$f")"
        PASS=$((PASS+1))
    else
        printf 'FAIL %s\n' "$(basename "$f")"
        head -8 "$ERR" | sed 's/^/     /'
        FAIL=$((FAIL+1))
    fi
done

if python3 DeepTreeEcho/TimeCrystal/Model/regenerate.py --check; then
    PASS=$((PASS+1))
else
    FAIL=$((FAIL+1))
fi

echo "----------------------------------------"
echo "Time crystal module verification: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
