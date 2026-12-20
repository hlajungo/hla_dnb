#pragma once
#include <CLI/CLI.hpp>
#include <string_view>
namespace hla_dnb::completion {
std::string_view get_bash_completion_script() noexcept;
void register_completion(CLI::App& app);
} // namespace hla_dnb::completion
