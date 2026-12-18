#include "hla_dnb/cli/register.hpp"
#ifdef ENABLE_LUDII
#include "ludii_entry.hpp"
#endif
//#include "alphazero/cli/register.hpp"
//#include "board_vision/cli/register.hpp"
// 根據你的模組繼續往下加...
#include <CLI/CLI.hpp>
int main(int argc, char** argv) {
  CLI::App app{ "Dots and Boxes Unified Toolchain", "dnb_hla" };
  app.require_subcommand(1); // 嚴格要求輸入子指令
  hla_dnb::cli::register_cli(app);
#ifdef ENABLE_LUDII
  hla_dnb::ludii::register_cli(app, argc, argv);
#endif
  //board_vision::cli::register_cli(app);
  //alphazero::cli::register_cli(app);
  CLI11_PARSE(app, argc, argv);
  return 0;
}
