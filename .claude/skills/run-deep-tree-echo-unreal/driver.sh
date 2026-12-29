#!/usr/bin/env bash
# driver.sh - build and drive the Deep Tree Echo Unreal modules without Unreal.
#
# Compiles the real translation units of the three modules in UnrealEngineCog.uproject
# (Source/DeepTreeEcho, Source/UnrealEcho, Source/DeepTreeEchoAvatar) against the engine stand-ins
# in StandaloneShim/, links them with host.cpp, and runs the result as a line-oriented REPL.
#
#   driver.sh build          compile + link; lists what could not be hosted and why
#   driver.sh run [file]     run host commands from a file or stdin, echoing each one
#   driver.sh repl           interactive host (use under tmux)
#   driver.sh smoke          spawn and tick every component class, one process each
#   driver.sh check          the repo's own engine-free checks (harnesses, syntax, UHT rules)
#   driver.sh clean          delete the build directory
#
# Include paths come from Source/DeepTreeEcho/DeepTreeEcho.Build.cs, so a header that only
# resolves through a path UnrealBuildTool would not have fails here too.
#
# Build output goes to $DTE_HOST_BUILD (default: ${TMPDIR:-/tmp}/dte-unreal-host), never the repo.
# $DTE_HOST_CXXFLAGS adds compiler flags (e.g. sanitizers); changing it rebuilds everything.

set -uo pipefail

SKILL_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SKILL_DIR}/../../.." && pwd)"
BUILD="${DTE_HOST_BUILD:-${TMPDIR:-/tmp}/dte-unreal-host}"
CXX="${CXX:-g++}"
HOST="${BUILD}/dte-host"

die() { echo "driver: $*" >&2; exit 2; }

units() {
  find "${ROOT}/Source/DeepTreeEcho" "${ROOT}/Source/UnrealEcho" "${ROOT}/Source/DeepTreeEchoAvatar" \
       -name '*.cpp' | sort
}

include_flags() {
  local flags="-I${ROOT}/StandaloneShim -I${BUILD}/gen"
  flags+=" -I${ROOT}/Source/DeepTreeEcho -I${ROOT}/Source/UnrealEcho -I${ROOT}/Source/DeepTreeEchoAvatar/Public"
  # PublicIncludePaths from Build.cs: Path.Combine(DeepTreeEchoRoot, "X") -> DeepTreeEcho/X
  local dir
  while IFS= read -r dir; do
    flags+=" -I${ROOT}/DeepTreeEcho/${dir}"
  done < <(grep -oE 'Path\.Combine\(DeepTreeEchoRoot, "[A-Za-z0-9_]+"\)' "${ROOT}/Source/DeepTreeEcho/DeepTreeEcho.Build.cs" \
           | sed -E 's/.*"([A-Za-z0-9_]+)"\)/\1/')
  # PrivateIncludePaths from Build.cs (ReservoirCpp, Eigen, Taskflow)
  flags+=" -I${ROOT}/ReservoirEcho/reservoircpp_cpp/include -I${ROOT}/ReservoirEcho/external/eigen-3.4.0"
  flags+=" -I${ROOT}/ReservoirEcho/external/taskflow-3.8.0"
  echo "${flags}"
}

cmd_build() {
  command -v "${CXX}" >/dev/null 2>&1 || die "compiler '${CXX}' not found (apt-get install -y g++ make)"
  command -v make >/dev/null 2>&1 || die "make not found (apt-get install -y make)"
  mkdir -p "${BUILD}/obj" "${BUILD}/gen" "${BUILD}/log"

  # 1. UHT output does not exist here. Stub every *.generated.h the stand-ins do not already have.
  local name stubbed=0
  rm -f "${BUILD}"/gen/*.generated.h
  while IFS= read -r name; do
    if [[ ! -f "${ROOT}/StandaloneShim/${name}" ]]; then
      echo "// stub written by driver.sh: StandaloneShim/ has none for this header" > "${BUILD}/gen/${name}"
      stubbed=$((stubbed + 1))
    fi
  done < <(grep -rhoE '#include "[A-Za-z0-9_/]+\.generated\.h"' "${ROOT}/Source" | sed -E 's/.*"(.*\/)?([^/"]+)"/\2/' | sort -u)

  # 2. One object per translation unit, via make so rebuilds are incremental. -k: a unit that
  #    does not compile must not stop the others.
  #    Every object also depends on flags.stamp, rewritten only when the flags change, so an
  #    edit to Build.cs include paths or to DTE_HOST_CXXFLAGS rebuilds everything.
  local mk="${BUILD}/Makefile" src base objs="" flags
  flags="${CXX} -std=c++20 -O1 -w -MMD -MP ${DTE_HOST_CXXFLAGS:-} $(include_flags)"
  [[ "$(cat "${BUILD}/flags.stamp" 2>/dev/null)" == "${flags}" ]] || echo "${flags}" > "${BUILD}/flags.stamp"
  local dup
  dup="$(units | xargs -n1 basename | sort | uniq -d)"
  [[ -z "${dup}" ]] || die "two translation units share a basename: ${dup}"
  {
    echo "CXX := ${CXX}"
    echo "CXXFLAGS := -std=c++20 -O1 -w -MMD -MP ${DTE_HOST_CXXFLAGS:-}"
    echo "INC := $(include_flags)"
    echo ".PHONY: units"
    while IFS= read -r src; do
      base="$(basename "${src}" .cpp)"
      objs+=" obj/${base}.o"
      echo "obj/${base}.o: ${src} flags.stamp"
      printf '\t@$(CXX) $(CXXFLAGS) $(INC) -c $< -o $@ 2> log/%s.err || { rm -f $@; exit 1; }\n' "${base}"
    done < <(units)
    echo "units:${objs}"
    echo "-include \$(wildcard obj/*.d)"
  } > "${mk}"
  make -C "${BUILD}" -k -j"$(nproc)" units >/dev/null 2>&1

  local total=0 built=0
  local -a failed=()
  while IFS= read -r src; do
    base="$(basename "${src}" .cpp)"
    total=$((total + 1))
    if [[ -f "${BUILD}/obj/${base}.o" ]]; then built=$((built + 1)); else failed+=("${src}"); fi
  done < <(units)

  # 3. Registry: every UActorComponent subclass whose own .cpp built.
  local reg="${BUILD}/gen/registry.inc.new" hdr class classes=0
  : > "${reg}"
  local list=""
  while IFS= read -r hdr; do
    [[ -f "${BUILD}/obj/$(basename "${hdr}" .h).o" ]] || continue
    while IFS= read -r class; do
      [[ -n "${class}" ]] || continue
      grep -q "#include \"$(basename "${hdr}")\"" "${reg}" || echo "#include \"$(basename "${hdr}")\"" >> "${reg}"
      echo "#define DTE_HAS_${class} 1" >> "${reg}"
      list+=" X(${class})"
      classes=$((classes + 1))
    done < <(grep -oE '^class +([A-Z_]+_API +)?U[A-Za-z0-9_]+ *: *public +UActorComponent' "${hdr}" \
             | sed -E 's/^class +([A-Z_]+_API +)?(U[A-Za-z0-9_]+).*/\2/')
  done < <(find "${ROOT}/Source" -name '*.h' | sort)
  echo "#define DTE_HOST_CLASSES(X)${list}" >> "${reg}"
  if ! cmp -s "${reg}" "${BUILD}/gen/registry.inc"; then mv "${reg}" "${BUILD}/gen/registry.inc"; else rm -f "${reg}"; fi

  # 4. The host itself, then link everything.
  local hosto="${BUILD}/host.o"
  if [[ ! -f "${hosto}" || "${SKILL_DIR}/host.cpp" -nt "${hosto}" || "${BUILD}/gen/registry.inc" -nt "${hosto}" \
        || "${BUILD}/flags.stamp" -nt "${hosto}" \
        || -n "$(find "${ROOT}/Source" "${ROOT}/DeepTreeEcho" "${ROOT}/StandaloneShim" -name '*.h' -newer "${hosto}" -print -quit)" ]]; then
    # shellcheck disable=SC2046
    if ! "${CXX}" -std=c++20 -O1 -w ${DTE_HOST_CXXFLAGS:-} $(include_flags) -c "${SKILL_DIR}/host.cpp" -o "${hosto}" 2> "${BUILD}/log/host.err"; then
      rm -f "${hosto}" "${HOST}"
      echo "FAIL host.cpp did not compile:"; grep -m6 -E 'error' "${BUILD}/log/host.err" | sed 's/^/     /'
      return 1
    fi
  fi
  # shellcheck disable=SC2086
  if ! "${CXX}" ${DTE_HOST_CXXFLAGS:-} -o "${HOST}" "${hosto}" "${BUILD}"/obj/*.o -lpthread 2> "${BUILD}/log/link.err"; then
    rm -f "${HOST}"
    echo "FAIL link:"; grep -m8 -E 'undefined reference|multiple definition' "${BUILD}/log/link.err" | sed 's/^/     /'
    return 1
  fi

  # A unit that fails only because StandaloneShim/ has no stand-in for an ENGINE header cannot be
  # hosted, and that is expected. Anything else - a real error, or a project header that does not
  # resolve through the Build.cs include paths - is a broken module.
  local f err missing broken=0
  local -a report=()
  for f in "${failed[@]:-}"; do
    [[ -n "${f}" ]] || continue
    err="$(grep -m1 -E 'error' "${BUILD}/log/$(basename "${f}" .cpp).err" | sed -E "s#${ROOT}/##g")"
    missing="$(sed -nE 's/.*fatal error: ([^:]+): No such file or directory.*/\1/p' <<<"${err}")"
    if [[ -n "${missing}" && -z "$(find "${ROOT}/Source" "${ROOT}/DeepTreeEcho" -name "$(basename "${missing}")" -print -quit)" ]]; then
      report+=("not hosted: ${f#"${ROOT}"/} (no stand-in for engine header ${missing})")
    else
      report+=("BROKEN: ${f#"${ROOT}"/}" "     ${err}")
      broken=$((broken + 1))
    fi
  done

  if [[ "${QUIET:-0}" -eq 0 || ${broken} -gt 0 ]]; then
    echo "built ${built}/${total} translation units, ${classes} component classes, ${stubbed} generated.h stubs"
    [[ ${#report[@]} -eq 0 ]] || printf '%s\n' "${report[@]}"
    echo "host: ${HOST}"
  fi
  [[ ${broken} -eq 0 ]]
}

ensure_built() { QUIET=1 cmd_build || die "the module does not build - fix the BROKEN units above"; }

cmd_run() {
  ensure_built
  if [[ $# -ge 1 ]]; then
    [[ -f "$1" ]] || die "no such script: $1"
    "${HOST}" --echo < "$1"
  else
    "${HOST}" --echo
  fi
}

cmd_repl() { ensure_built; exec "${HOST}"; }

cmd_smoke() {
  ensure_built
  local class out status pass=0 fail=0
  while IFS= read -r class; do
    out="$(printf 'spawn %s\ntick 2\n' "${class}" | "${HOST}" --echo 2>&1)"; status=$?
    if [[ ${status} -eq 0 ]]; then
      printf 'PASS  %-34s %s\n' "${class}" "$(tail -1 <<<"${out}")"; pass=$((pass + 1))
    elif [[ ${status} -ge 128 ]]; then
      printf 'CRASH %-34s signal %d (%s)\n' "${class}" $((status - 128)) "$(kill -l $((status - 128)) 2>/dev/null)"; fail=$((fail + 1))
    else
      printf 'FAIL  %-34s %s\n' "${class}" "$(grep -m1 -E '^error|runtime error|ERROR:' <<<"${out}")"; fail=$((fail + 1))
    fi
  done < <(echo classes | "${HOST}" --echo | awk 'NR > 1 {print $1}')
  echo "smoke: ${pass} passed, ${fail} failed"
  [[ ${fail} -eq 0 ]]
}

cmd_check() {
  local fail=0
  cd "${ROOT}" || die "cannot cd to ${ROOT}"
  run() { echo "--- $*"; if "$@" > "${BUILD}/log/check.out" 2>&1; then tail -1 "${BUILD}/log/check.out"; else tail -15 "${BUILD}/log/check.out"; fail=$((fail + 1)); fi; }
  mkdir -p "${BUILD}/log"
  run ./DeepTreeEcho/Tests/run_all.sh --syntax
  local script
  for script in Scripts/verify-*.sh; do run bash "${script}"; done
  run python3 Scripts/uht_parity_check.py
  echo "check: ${fail} failed"
  [[ ${fail} -eq 0 ]]
}

case "${1:-}" in
  build) shift; cmd_build "$@" ;;
  run)   shift; cmd_run "$@" ;;
  repl)  shift; cmd_repl ;;
  smoke) shift; cmd_smoke ;;
  check) shift; cmd_check ;;
  clean) rm -rf "${BUILD}"; echo "removed ${BUILD}" ;;
  *) sed -n '2,/^$/p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac
