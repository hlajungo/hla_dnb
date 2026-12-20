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

# 1. validate --help: exit 0
"${BIN}" validate --help >/dev/null 2>&1
rc=$?
if [[ ${rc} -ne 0 ]]; then
  fail "validate --help exited with ${rc}"
fi

# 2. Small-board validate run: exit 0
(
  cd "${TMPDIR}" || exit 1
  "${BIN}" validate -H 2 -W 2 --ai1 Negamax_tt --ai2 Negamax_tt_sd2 \
    --ai1_tt_size 1024 --ai2_tt_size 1024 -E 3 -n 5 \
    --log "${TMPDIR}/validation_errors.log"
)
rc=$?
if [[ ${rc} -ne 0 ]]; then
  fail "validate small board exited with ${rc}"
fi

# 3. Illegal argument -H 9: exit != 0
"${BIN}" validate -H 9 -W 2 --ai1 Negamax_tt --ai2 Negamax_tt_sd2 -E 3 -n 5 >/dev/null 2>&1
rc=$?
if [[ ${rc} -eq 0 ]]; then
  fail "validate with -H 9 unexpectedly succeeded (exit 0)"
fi

# 4. Illegal argument -E 20 (exceeds 2x2 max edges 12): exit != 0
"${BIN}" validate -H 2 -W 2 --ai1 Negamax_tt --ai2 Negamax_tt_sd2 -E 20 -n 5 >/dev/null 2>&1
rc=$?
if [[ ${rc} -eq 0 ]]; then
  fail "validate with -E 20 unexpectedly succeeded (exit 0)"
fi

echo "PASS: test_validate"
