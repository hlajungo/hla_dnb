#include "completion.hpp"
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <functional>
#include <iostream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
namespace hla_dnb::completion {
namespace {
std::string_view trim_ws(std::string_view sv) noexcept {
  while(!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front()))) {
    sv.remove_prefix(1);
  }
  while(!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back()))) {
    sv.remove_suffix(1);
  }
  return sv;
}
void collect_visible_options(CLI::App* app, std::vector<CLI::Option*>& out) {
  for(CLI::Option* opt: app->get_options()) {
    if(opt == nullptr || opt->get_group().empty() || !opt->nonpositional()) continue;
    out.push_back(opt);
  }
  for(CLI::App* sub: app->get_subcommands(std::function<bool(CLI::App*)>{})) {
    if(sub == nullptr || sub->get_disabled()) continue;
    if(sub->get_name().empty()) { collect_visible_options(sub, out); }
  }
}
void collect_visible_subcommands(CLI::App* app, std::vector<CLI::App*>& out) {
  for(CLI::App* sub: app->get_subcommands(std::function<bool(CLI::App*)>{})) {
    if(sub == nullptr || sub->get_disabled()) continue;
    if(sub->get_name().empty()) {
      collect_visible_subcommands(sub, out);
    } else if(!sub->get_group().empty()) {
      out.push_back(sub);
    }
  }
}
CLI::Option* find_option(CLI::App* app, std::string_view token) {
  if(token.size() < 2 || token[0] != '-') return nullptr;
  std::vector<CLI::Option*> opts;
  collect_visible_options(app, opts);
  const std::string tok_str(token);
  for(CLI::Option* opt: opts) {
    if(opt->check_name(tok_str)) return opt;
  }
  return nullptr;
}
CLI::App* find_subcommand(CLI::App* app, std::string_view token) {
  if(token.empty()) return nullptr;
  std::vector<CLI::App*> subs;
  collect_visible_subcommands(app, subs);
  const std::string tok_str(token);
  for(CLI::App* sub: subs) {
    if(sub->check_name(tok_str)) return sub;
  }
  return nullptr;
}
void extract_set_items(std::string_view desc, std::vector<std::string>& out,
    std::unordered_set<std::string>& seen) {
  std::size_t pos= 0;
  while(pos < desc.size()) {
    const std::size_t open= desc.find('{', pos);
    if(open == std::string_view::npos) break;
    const std::size_t close= desc.find('}', open + 1);
    if(close == std::string_view::npos) break;
    const std::string_view body= desc.substr(open + 1, close - open - 1);
    std::size_t item_start= 0;
    while(item_start <= body.size()) {
      const std::size_t comma= body.find(',', item_start);
      const std::size_t item_end= (comma == std::string_view::npos) ? body.size() : comma;
      std::string_view item= trim_ws(body.substr(item_start, item_end - item_start));
      if(const std::size_t arrow= item.find("->"); arrow != std::string_view::npos) {
        item= trim_ws(item.substr(0, arrow));
      }
      if(!item.empty()) {
        std::string val(item);
        if(seen.insert(val).second) { out.push_back(std::move(val)); }
      }
      if(comma == std::string_view::npos) break;
      item_start= comma + 1;
    }
    pos= close + 1;
  }
}
std::vector<std::string> extract_validator_candidates(CLI::Option* opt) {
  std::vector<std::string> out;
  std::unordered_set<std::string> seen;
  for(int idx= 0;; ++idx) {
    CLI::Validator* validator= nullptr;
    try {
      validator= opt->get_validator(idx);
    } catch(const CLI::OptionNotFound&) { break; }
    if(validator == nullptr || !validator->get_active()) continue;
    const std::string desc= validator->get_description();
    if(!desc.empty()) { extract_set_items(desc, out, seen); }
  }
  return out;
}
void emit_candidates(
    const std::vector<std::string>& candidates, std::string_view prefix) {
  std::unordered_set<std::string> printed;
  for(const std::string& cand: candidates) {
    if(cand.starts_with(prefix) && printed.insert(cand).second) {
      std::cout << cand << '\n';
    }
  }
}
void run_complete(CLI::App& root_app, const std::vector<std::string>& raw_args) {
  if(raw_args.empty()) return;
  long long cword_ll= -1;
  try {
    std::size_t parsed_len= 0;
    cword_ll= std::stoll(raw_args[0], &parsed_len, 10);
    if(parsed_len != raw_args[0].size() || cword_ll < 1) return;
  } catch(...) { return; }
  const std::size_t cword= static_cast<std::size_t>(cword_ll);
  const std::size_t num_words= raw_args.size() - 1;
  auto word_at= [&](std::size_t idx) -> const std::string& { return raw_args[idx + 1]; };
  const std::string cur= (cword < num_words) ? word_at(cword) : std::string{};
  const std::size_t limit= std::min(cword, num_words);
  CLI::App* active_app= &root_app;
  CLI::Option* pending_opt= nullptr;
  int pending_remaining= 0;
  bool positional_only= false;
  for(std::size_t i= 1; i < limit; ++i) {
    const std::string& tok= word_at(i);
    if(pending_opt != nullptr) {
      if(tok == "=") continue;
      --pending_remaining;
      if(pending_remaining <= 0) {
        pending_opt= nullptr;
        pending_remaining= 0;
      }
      continue;
    }
    if(positional_only) continue;
    if(tok == "--") {
      positional_only= true;
      continue;
    }
    if(!tok.empty() && tok[0] == '-') {
      if(tok.find('=') != std::string::npos) continue;
      CLI::Option* opt= find_option(active_app, tok);
      if(opt != nullptr && opt->get_type_size_max() > 0) {
        pending_opt= opt;
        pending_remaining= std::max(1, opt->get_items_expected_min());
      }
      continue;
    }
    if(CLI::App* sub= find_subcommand(active_app, tok); sub != nullptr) {
      active_app= sub;
    }
  }
  if(pending_opt != nullptr) {
    const auto values= extract_validator_candidates(pending_opt);
    emit_candidates(values, cur);
    return;
  }
  if(!positional_only && !cur.empty() && cur[0] == '-') {
    if(const std::size_t eq_pos= cur.find('='); eq_pos != std::string::npos) {
      const std::string flag_part= cur.substr(0, eq_pos);
      const std::string val_prefix= cur.substr(eq_pos + 1);
      if(CLI::Option* opt= find_option(active_app, flag_part);
          opt != nullptr && opt->get_type_size_max() > 0) {
        std::vector<std::string> prefixed_vals;
        for(const std::string& val: extract_validator_candidates(opt)) {
          if(val.starts_with(val_prefix)) {
            prefixed_vals.push_back(flag_part + "=" + val);
          }
        }
        emit_candidates(prefixed_vals, cur);
        return;
      }
    }
  }
  std::vector<std::string> candidates;
  if(!positional_only) {
    std::vector<CLI::App*> subs;
    collect_visible_subcommands(active_app, subs);
    for(CLI::App* sub: subs) {
      candidates.push_back(sub->get_name());
      for(const std::string& alias: sub->get_aliases()) { candidates.push_back(alias); }
    }
    std::vector<CLI::Option*> opts;
    collect_visible_options(active_app, opts);
    for(CLI::Option* opt: opts) {
      for(const std::string& sname: opt->get_snames()) {
        candidates.push_back("-" + sname);
      }
      for(const std::string& lname: opt->get_lnames()) {
        candidates.push_back("--" + lname);
      }
    }
  }
  emit_candidates(candidates, cur);
}
} // namespace
std::string_view get_bash_completion_script() noexcept {
  return "# Thin Bash completion bridge for hla_dnb.\n"
         "# Usage:\n"
         "#   source script/hla_dnb_completion.bash\n"
         "# or:\n"
         "#   eval \"$(./build/bin/hla_dnb --print-completion bash)\"\n"
         "\n"
         "_hla_dnb_completions() {\n"
         "  local cur cmd candidates\n"
         "  cur=\"${COMP_WORDS[COMP_CWORD]}\"\n"
         "  cmd=\"${COMP_WORDS[0]}\"\n"
         "  if [[ -z \"${cmd}\" ]] || ! command -v \"${cmd}\" >/dev/null 2>&1; then\n"
         "    COMPREPLY=()\n"
         "    return 0\n"
         "  fi\n"
         "  candidates=\"$(\"${cmd}\" _complete \"${COMP_CWORD}\" \"${COMP_WORDS[@]}\" "
         "2>/dev/null)\" || {\n"
         "    COMPREPLY=()\n"
         "    return 0\n"
         "  }\n"
         "  if [[ -z \"${candidates}\" ]]; then\n"
         "    COMPREPLY=()\n"
         "    return 0\n"
         "  fi\n"
         "  mapfile -t COMPREPLY < <(compgen -W \"${candidates}\" -- \"${cur}\")\n"
         "}\n"
         "\n"
         "complete -F _hla_dnb_completions hla_dnb\n";
}
void register_completion(CLI::App& app) {
  app.add_option_function<std::string>(
         "--print-completion",
         [](const std::string& shell) {
           if(shell == "bash") {
             std::cout << get_bash_completion_script();
             throw CLI::Success();
           }
         },
         "Print shell completion script and exit")
      ->check(CLI::IsMember({ "bash" }))
      ->trigger_on_parse();
  auto* cmd_complete= app.add_subcommand("_complete", "");
  cmd_complete->group("");
  cmd_complete->set_help_flag();
  cmd_complete->allow_extras();
  cmd_complete->prefix_command();
  cmd_complete->callback(
      [&app, cmd_complete]() { run_complete(app, cmd_complete->remaining()); });
}
} // namespace hla_dnb::completion
