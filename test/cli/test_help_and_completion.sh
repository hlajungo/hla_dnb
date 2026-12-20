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

# 1. --help: exit 0 and must not expose hidden _complete subcommand
help_out="$("${BIN}" --help 2>&1)"
rc=$?
if [[ ${rc} -ne 0 ]]; then
  fail "--help exited with ${rc}"
fi
if grep -q '_complete' <<< "${help_out}"; then
  fail "--help output unexpectedly contains '_complete'"
fi

# 2. --print-completion bash: exit 0 and non-empty bash script
comp_out="$("${BIN}" --print-completion bash 2>&1)"
rc=$?
if [[ ${rc} -ne 0 ]]; then
  fail "--print-completion bash exited with ${rc}"
fi
if [[ -z "${comp_out}" ]] || ! grep -q '_hla_dnb_completions' <<< "${comp_out}"; then
  fail "--print-completion bash output missing expected completion function"
fi

# 3. --print-completion zsh: exit != 0
"${BIN}" --print-completion zsh >/dev/null 2>&1
rc=$?
if [[ ${rc} -eq 0 ]]; then
  fail "--print-completion zsh unexpectedly succeeded (exit 0)"
fi

# 4. _complete subcommands
subcmd_out="$("${BIN}" _complete 1 hla_dnb "" 2>&1)"
rc=$?
if [[ ${rc} -ne 0 ]]; then
  fail "_complete subcommands exited with ${rc}"
fi
for kw in validate solve trace_tree; do
  if ! grep -qx "${kw}" <<< "${subcmd_out}"; then
    fail "_complete subcommands missing '${kw}'"
  fi
done

# 5. _complete --ai candidates
ai_out="$("${BIN}" _complete 3 hla_dnb solve --ai "" 2>&1)"
rc=$?
if [[ ${rc} -ne 0 ]]; then
  fail "_complete --ai exited with ${rc}"
fi
for kw in Negamax_tt_sd2 Negamax_tt Random; do
  if ! grep -qx "${kw}" <<< "${ai_out}"; then
    fail "_complete --ai missing '${kw}'"
  fi
done

# 6. _complete --stats candidates
stats_out="$("${BIN}" _complete 3 hla_dnb solve --stats "" 2>&1)"
rc=$?
if [[ ${rc} -ne 0 ]]; then
  fail "_complete --stats exited with ${rc}"
fi
for kw in Dummy_stats Monitor_stats Timing_stats; do
  if ! grep -qx "${kw}" <<< "${stats_out}"; then
    fail "_complete --stats missing '${kw}'"
  fi
done

# 7. Syntax check completion script
bash -n "${REPO_ROOT}/script/hla_dnb_completion.bash"
rc=$?
if [[ ${rc} -ne 0 ]]; then
  fail "bash -n script/hla_dnb_completion.bash exited with ${rc}"
fi

echo "PASS: test_help_and_completion"
