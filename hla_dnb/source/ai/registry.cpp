#include "hla_dnb/ai/registry.hpp"
#include <cstddef>
namespace hla_dnb::hla_dnb::ai {
AIRegistry::AIRegistry()
    : entries{
        AI_metadata{
            .name= "Negamax_tt_sd2",
            .description=
                "Alpha-Beta Negamax with TT, symmetry pruning, and SD2 endgame solver",
            .recommended= true,
            .uses_tt= true,
        },
        AI_metadata{
            .name= "Negamax_tt",
            .description= "Alpha-Beta Negamax with TT and symmetry pruning (baseline)",
            .recommended= false,
            .uses_tt= true,
        },
        AI_metadata{
            .name= "Random",
            .description= "Uniform random legal move baseline (no TT)",
            .recommended= false,
            .uses_tt= false,
        },
      } {}
const AIRegistry& AIRegistry::instance() {
  static const AIRegistry registry;
  return registry;
}
std::span<const AI_metadata> AIRegistry::all() const noexcept {
  return std::span<const AI_metadata>(entries.data(), entries.size());
}
std::vector<std::string> AIRegistry::names() const {
  std::vector<std::string> result;
  result.reserve(entries.size());
  for(const auto& entry: entries) { result.emplace_back(entry.name); }
  return result;
}
const AI_metadata* AIRegistry::find(std::string_view name) const noexcept {
  for(const auto& entry: entries) {
    if(entry.name == name) return &entry;
  }
  return nullptr;
}
bool AIRegistry::is_registered(std::string_view name) const noexcept {
  return find(name) != nullptr;
}
std::string_view AIRegistry::default_name() const noexcept {
  for(const auto& entry: entries) {
    if(entry.recommended) return entry.name;
  }
  return entries.empty() ? std::string_view{} : entries.front().name;
}
std::string AIRegistry::format_help_list() const {
  std::string out;
  for(std::size_t i= 0; i < entries.size(); ++i) {
    const auto& entry= entries[i];
    if(i > 0) out+= '\n';
    out+= "  - ";
    out+= entry.name;
    if(entry.recommended) out+= " [recommended]";
    out+= ": ";
    out+= entry.description;
  }
  return out;
}
} // namespace hla_dnb::hla_dnb::ai
