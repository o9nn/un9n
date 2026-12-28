#!/usr/bin/env bash
# =============================================================================
# verify-mastery-module.sh
# Standalone syntax check for the engine-module side of the mastery embodiment pipeline.
#
# Compiles, against the UE stand-ins in StandaloneShim/:
#   - MasteryEmbodimentComponent.cpp     the per-tick component (UCLASS)
#   - MasteryEmbodimentBindingUnit.cpp   pulls the binding's definitions into the module
#   - GamingMasterySystem.cpp            the one in-module provider the component snapshots
#
# This catches syntax errors, missing includes and API drift between these files and the
# engine-independent Mastery headers. It is NOT a UnrealBuildTool/UHT build: reflection,
# linking and real engine headers are not exercised.
#
# Usage: ./Scripts/verify-mastery-module.sh      Exit: 0 if all pass, 1 otherwise.
# =============================================================================
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

CXX="${CXX:-g++}"
FLAGS=(-std=c++17 -fsyntax-only -I StandaloneShim -I Source/DeepTreeEcho -I DeepTreeEcho -I DeepTreeEcho/Mastery)
ERR="$(mktemp)"
trap 'rm -f "$ERR"' EXIT

PASS=0
FAIL=0
for f in Source/DeepTreeEcho/MasteryEmbodimentComponent.cpp \
         Source/DeepTreeEcho/MasteryEmbodimentBindingUnit.cpp \
         Source/DeepTreeEcho/GamingMasterySystem.cpp; do
    if "$CXX" "${FLAGS[@]}" "$f" 2>"$ERR"; then
        printf 'OK   %s\n' "$(basename "$f")"
        PASS=$((PASS+1))
    else
        printf 'FAIL %s\n' "$(basename "$f")"
        head -8 "$ERR" | sed 's/^/     /'
        FAIL=$((FAIL+1))
    fi
done

# The binding's definitions must be emitted exactly once in the module, or the link fails with
# duplicate symbols.
INCLUDERS=$(grep -rl '#include "MasteryEmbodimentBinding.cpp"' Source/ | wc -l)
if [ "$INCLUDERS" -eq 1 ]; then
    echo "OK   MasteryEmbodimentBinding.cpp is compiled into the module exactly once"
    PASS=$((PASS+1))
else
    echo "FAIL MasteryEmbodimentBinding.cpp is included by $INCLUDERS module files (must be 1)"
    FAIL=$((FAIL+1))
fi

echo "----------------------------------------"
echo "Mastery module verification: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
