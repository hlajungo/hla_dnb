#pragma once
#include <CLI/CLI.hpp>
#include <cstdlib>
#include <iostream>
namespace hla_dnb::hla_dnb::cli {
#ifndef DISABLE_HLA_DNB
void register_cli(CLI::App& app);
#else
inline void register_cli(CLI::App& app) {
  auto* cmd= app.add_subcommand("core", "[DISABLED] Core HLA algorithms");
  cmd->callback([]() {
    std::cerr << "[FATAL] The 'hla_dnb' core module was explicitly disabled!\n";
    std::exit(EXIT_FAILURE);
  });
}
#endif
} // namespace hla_dnb::hla_dnb::cli
