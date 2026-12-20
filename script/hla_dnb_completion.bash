# Thin Bash completion bridge for hla_dnb.
# Usage:
#   source script/hla_dnb_completion.bash
# or:
#   eval "$(./build/bin/hla_dnb --print-completion bash)"

_hla_dnb_completions() {
  local cur cmd candidates
  cur="${COMP_WORDS[COMP_CWORD]}"
  cmd="${COMP_WORDS[0]}"
  if [[ -z "${cmd}" ]] || ! command -v "${cmd}" >/dev/null 2>&1; then
    COMPREPLY=()
    return 0
  fi
  candidates="$("${cmd}" _complete "${COMP_CWORD}" "${COMP_WORDS[@]}" 2>/dev/null)" || {
    COMPREPLY=()
    return 0
  }
  if [[ -z "${candidates}" ]]; then
    COMPREPLY=()
    return 0
  fi
  mapfile -t COMPREPLY < <(compgen -W "${candidates}" -- "${cur}")
}

complete -F _hla_dnb_completions hla_dnb
