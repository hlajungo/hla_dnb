#pragma once
#include <span>
#include <string>
#include <string_view>
#include <vector>
namespace hla_dnb::hla_dnb::ai {
struct AI_metadata {
  std::string_view name;
  std::string_view description;
  bool recommended= false;
  bool uses_tt= false;
};
class AIRegistry {
public:
  static const AIRegistry& instance();
  AIRegistry(const AIRegistry&)= delete;
  AIRegistry& operator=(const AIRegistry&)= delete;
  AIRegistry(AIRegistry&&)= delete;
  AIRegistry& operator=(AIRegistry&&)= delete;
  std::span<const AI_metadata> all() const noexcept;
  std::vector<std::string> names() const;
  const AI_metadata* find(std::string_view name) const noexcept;
  bool is_registered(std::string_view name) const noexcept;
  std::string_view default_name() const noexcept;
  std::string format_help_list() const;
private:
  AIRegistry();
  std::vector<AI_metadata> entries;
};
} // namespace hla_dnb::hla_dnb::ai
