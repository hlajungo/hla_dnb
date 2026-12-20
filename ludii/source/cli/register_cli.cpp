#include "ludii/cli/register_cli.hpp"
#include "hla_dnb/ai/registry.hpp"
#include "hla_dnb/cli/validators.hpp"
#include "ludii/adapter.hpp"
#include "ludii/ai_factory.hpp"
#include "ludii/jit.hpp"
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
namespace hla_dnb::ludii::cli {
namespace {
namespace core_cli= ::hla_dnb::hla_dnb::cli;
struct Ludii_options {
  int ludii_port= 0;
  int player_id= 0;
  int height= 0;
  int width= 0;
  std::string ai_class=
      std::string(::hla_dnb::hla_dnb::ai::AIRegistry::instance().default_name());
  int ai_tt_size= core_cli::TT_DEFAULT_CAPACITY;
  int time_limit_ms= 5000;
};
int run_ludii(const Ludii_options& opts) {
  if(!::hla_dnb::hla_dnb::ai::AIRegistry::instance().is_registered(opts.ai_class)) {
    std::cerr << "[ERROR] Unsupported AI class: " << opts.ai_class << "\n";
    return 1;
  }
  if((opts.height == 0) != (opts.width == 0)) {
    std::cerr << "[ERROR] Both -H/--height and -W/--width must be specified together "
                 "(or omit both for auto-detection).\n";
    return 1;
  }
  int target_h= opts.height;
  int target_w= opts.width;
  if(target_h == 0 && target_w == 0) {
    if(!probe_board_dimensions(opts.ludii_port, target_h, target_w)) { return 1; }
  }
  const Ludii_build_config target_cfg{ target_h, target_w, opts.ai_class,
    opts.ai_tt_size };
  ensure_compiled_and_switch(target_cfg, read_proc_cmdline());
  const Ludii_ai_registry registry= Ludii_ai_registry::create_compiled_default();
  std::unique_ptr<Ludii_ai_engine> engine= registry.create(opts.ai_class);
  Ludii_adapter adapter(
      opts.ludii_port, opts.player_id, std::move(engine), opts.time_limit_ms);
  return adapter.run();
}
} // namespace
void register_cli(CLI::App& app) {
  auto opts= std::make_shared<Ludii_options>();
  auto* cmd= app.add_subcommand(
      "ludii", "Connect to Ludii local network interface and play Dots and Boxes");
  cmd->add_option(
         "ludii_port", opts->ludii_port, "TCP port Ludii is listening on (1..65535)")
      ->required()
      ->check(CLI::Range(1, 65535));
  cmd->add_option("player_id", opts->player_id,
         "Player index: 0 = first player (P1), 1 = second player (P2)")
      ->required()
      ->check(CLI::Range(0, 1));
  cmd->add_option("-H,--height", opts->height,
         "Board height (1..7; omit both -H and -W to auto-detect)")
      ->check(CLI::Range(core_cli::BOARD_MIN_DIM, core_cli::BOARD_MAX_DIM));
  cmd->add_option("-W,--width", opts->width,
         "Board width (1..7; omit both -H and -W to auto-detect)")
      ->check(CLI::Range(core_cli::BOARD_MIN_DIM, core_cli::BOARD_MAX_DIM));
  cmd->add_option("--ai", opts->ai_class, core_cli::format_ai_help("AI class", true))
      ->check(CLI::IsMember(::hla_dnb::hla_dnb::ai::AIRegistry::instance().names()));
  cmd->add_option("--ai_tt_size,--tt_size", opts->ai_tt_size,
         core_cli::format_tt_size_help("TT capacity for AI", false))
      ->check(core_cli::make_tt_size_validator());
  cmd->add_option("--time_limit", opts->time_limit_ms,
         "Max thinking time per move in ms (>= 0; 0 = unlimited, default: 5000)")
      ->check(CLI::NonNegativeNumber);
  cmd->callback([opts]() {
    core_cli::validate_ai_tt_compatibility(
        "--ai_tt_size", opts->ai_class, opts->ai_tt_size);
    const int rc= run_ludii(*opts);
    if(rc != 0) std::exit(rc);
  });
}
} // namespace hla_dnb::ludii::cli
