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

fail() {
  echo "FAIL: $*" >&2
  exit 1
}

# 1. ludii --help: exit 0
"${BIN}" ludii --help >/dev/null 2>&1
rc=$?
if [[ ${rc} -ne 0 ]]; then
  fail "ludii --help exited with ${rc}"
fi

# 2. Illegal argument --ai_tt_size 2147483648 (rejected before any network I/O): exit != 0
"${BIN}" ludii 5000 0 --ai_tt_size 2147483648 >/dev/null 2>&1
rc=$?
if [[ ${rc} -eq 0 ]]; then
  fail "ludii with --ai_tt_size 2147483648 unexpectedly succeeded (exit 0)"
fi

# 3. Illegal argument --time_limit -1 (rejected before any network I/O): exit != 0
"${BIN}" ludii 5000 0 --time_limit -1 >/dev/null 2>&1
rc=$?
if [[ ${rc} -eq 0 ]]; then
  fail "ludii with --time_limit -1 unexpectedly succeeded (exit 0)"
fi

echo "PASS: test_ludii"
