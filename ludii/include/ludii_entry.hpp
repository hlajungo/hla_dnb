#pragma once
#include <CLI/CLI.hpp>
#include <string>
#include <vector>

namespace hla_dnb::ludii {

struct Ludii_options {
  int ludii_port= 0;
  int player_id= 0;
  int height= 0;
  int width= 0;
  std::string ai_class= "Negamax_tt_sd2";
  int ai_tt_size= 16777216;
  int time_limit_ms= 5000;
  std::vector<std::string> raw_argv;
};

int run(const Ludii_options& opts);
int run(int ludii_port, int player_id);
void register_cli(CLI::App& app, int argc= 0, char** argv= nullptr);

} // namespace hla_dnb::ludii
