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

# 1. trace_tree --help: exit 0
"${BIN}" trace_tree --help >/dev/null 2>&1
rc=$?
if [[ ${rc} -ne 0 ]]; then
  fail "trace_tree --help exited with ${rc}"
fi

# 2. Small-board trace_tree from non-project-root directory with relative --out
(
  cd "${TMPDIR}" || exit 1
  "${BIN}" trace_tree -H 2 -W 2 --ai Negamax_tt_sd2 --tt_size 1024 --out rel_trace.txt
)
rc=$?
if [[ ${rc} -ne 0 ]]; then
  fail "trace_tree small board exited with ${rc}"
fi
if [[ ! -s "${TMPDIR}/rel_trace.txt" ]]; then
  fail "expected non-empty output file at ${TMPDIR}/rel_trace.txt"
fi

# 3. Illegal argument --ai Foo: exit != 0
"${BIN}" trace_tree -H 2 -W 2 --ai Foo --out "${TMPDIR}/bad_ai.txt" >/dev/null 2>&1
rc=$?
if [[ ${rc} -eq 0 ]]; then
  fail "trace_tree with --ai Foo unexpectedly succeeded (exit 0)"
fi

echo "PASS: test_trace_tree"
