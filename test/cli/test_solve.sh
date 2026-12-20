#!/usr/bin/env bash
set -u

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"

BIN="${1:-build/bin/hla_dnb}"
if [[ "${BIN}" != /* ]]; then
  if [[ -e "${BIN}" ]]; then
    BIN="$(cd "$(dirname "${BIN}")" && pwd)/$(basename "${BIN}")"
  elif [[ -e "${REPO_ROOT}/${BIN}" ]]; then
    BIN="${REPO_ROOT}/${BIN}"
  fi
fi

if [[ ! -x "${BIN}" ]]; then
  echo "FAIL: executable not found or not executable: ${BIN}" >&2
  exit 1
fi

TMPDIR="$(mktemp -d)"
trap 'rm -rf "${TMPDIR}"' EXIT

fail() {
  echo "FAIL: $*" >&2
  exit 1
}

# 1. solve --help: exit 0
"${BIN}" solve --help >/dev/null 2>&1
rc=$?
if [[ ${rc} -ne 0 ]]; then
  fail "solve --help exited with ${rc}"
fi

# 2. Small-board solve from non-project-root directory (verifies JIT path decoupling).
# Note: run_solve_internal currently prints the solve report to stdout and does not
# write --out to disk; check exit code and expected stdout report (and if the file is
# ever created in the future, ensure it is non-empty).
solve_out="$(
  cd "${TMPDIR}" || exit 1
  "${BIN}" solve -H 2 -W 2 --ai Negamax_tt_sd2 --tt_size 1024 --out rel_solve.txt 2>&1
)"
rc=$?
if [[ ${rc} -ne 0 ]]; then
  echo "${solve_out}" >&2
  fail "solve small board exited with ${rc}"
fi
if ! grep -q '\[SUCCESS\] Solve complete\.' <<< "${solve_out}" || \
   ! grep -q 'Best score:' <<< "${solve_out}"; then
  echo "${solve_out}" >&2
  fail "solve output missing expected completion/score report"
fi
if [[ -e "${TMPDIR}/rel_solve.txt" && ! -s "${TMPDIR}/rel_solve.txt" ]]; then
  fail "output file ${TMPDIR}/rel_solve.txt exists but is empty"
fi

# 3. Illegal argument --tt_size 123: exit != 0
"${BIN}" solve -H 2 -W 2 --ai Negamax_tt_sd2 --tt_size 123 --out "${TMPDIR}/bad_tt.txt" >/dev/null 2>&1
rc=$?
if [[ ${rc} -eq 0 ]]; then
  fail "solve with --tt_size 123 unexpectedly succeeded (exit 0)"
fi

# 4. Illegal argument --stats BadStats: exit != 0
"${BIN}" solve -H 2 -W 2 --ai Negamax_tt_sd2 --stats BadStats --out "${TMPDIR}/bad_stats.txt" >/dev/null 2>&1
rc=$?
if [[ ${rc} -eq 0 ]]; then
  fail "solve with --stats BadStats unexpectedly succeeded (exit 0)"
fi

echo "PASS: test_solve"
