#!/usr/bin/env bash
# =============================================================================
# verify-eukaryoticml-module.sh
# Standalone checks for the EukaryoticML cell.
#
#   - EukaryoticCellComponent.cpp compiles against the UE stand-ins in StandaloneShim/.
#     This catches syntax errors, missing includes and API drift between the component and the
#     engine-independent core in DeepTreeEcho/EukaryoticML/. It is NOT a UnrealBuildTool/UHT
#     build: reflection, linking and real engine headers are not exercised.
#   - The contract (DeepTreeEcho/EukaryoticML/Model/eml_contract.json) still has the manifest
#     hash it declares, its stated counts match its tables, every default is in range, and
#     EukaryoticCellData.h is exactly what it generates.
#
# The core's behaviour is tested by DeepTreeEcho/EukaryoticML/Tests/StandaloneEukaryoticCell.cpp,
# which DeepTreeEcho/Tests/run_all.sh picks up.
#
# Usage: ./Scripts/verify-eukaryoticml-module.sh      Exit: 0 if all pass, 1 otherwise.
# =============================================================================
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

CXX="${CXX:-g++}"
FLAGS=(-std=c++17 -fsyntax-only -I StandaloneShim -I Source/DeepTreeEcho -I DeepTreeEcho -I DeepTreeEcho/EukaryoticML)
ERR="$(mktemp)"
trap 'rm -f "$ERR"' EXIT

FAIL=0
for f in Source/DeepTreeEcho/EukaryoticCellComponent.cpp; do
    if "$CXX" "${FLAGS[@]}" "$f" 2>"$ERR"; then
        printf 'OK   %s\n' "$(basename "$f")"
    else
        printf 'FAIL %s\n' "$(basename "$f")"
        head -8 "$ERR" | sed 's/^/     /'
        FAIL=$((FAIL+1))
    fi
done

python3 DeepTreeEcho/EukaryoticML/Model/regenerate.py --check || FAIL=$((FAIL+1))

echo "----------------------------------------"
if [ "$FAIL" -eq 0 ]; then echo "EukaryoticML module verification: passed"; else echo "EukaryoticML module verification: FAILED"; fi
[ "$FAIL" -eq 0 ]
