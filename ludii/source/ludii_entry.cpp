#include "ludii_entry.hpp"
#include "ludii_adapter.hpp"
#include "ludii_ai_factory.hpp"
#include "ludii_jit.hpp"
#include <cstdlib>
#include <iostream>
#include <memory>

namespace hla_dnb::ludii {

int run(const Ludii_options& opts) {
  if(!Ludii_ai_registry::is_supported_ai(opts.ai_class)) {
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

  const Ludii_build_config target_cfg{
      target_h, target_w, opts.ai_class, opts.ai_tt_size};
  ensure_compiled_and_switch(target_cfg, opts.raw_argv);

  const Ludii_ai_registry registry= Ludii_ai_registry::create_compiled_default();
  std::unique_ptr<Ludii_ai_engine> engine= registry.create(opts.ai_class);

  Ludii_adapter adapter(
      opts.ludii_port, opts.player_id, std::move(engine), opts.time_limit_ms);
  return adapter.run();
}

int run(int ludii_port, int player_id) {
  Ludii_options opts;
  opts.ludii_port= ludii_port;
  opts.player_id= player_id;
  return run(opts);
}

void register_cli(CLI::App& app, int argc, char** argv) {
  auto opts= std::make_shared<Ludii_options>();
  if(argc > 0 && argv != nullptr) {
    opts->raw_argv.reserve(static_cast<size_t>(argc));
    for(int i= 0; i < argc; ++i) {
      if(argv[i] != nullptr) opts->raw_argv.emplace_back(argv[i]);
    }
  }

  auto* cmd= app.add_subcommand(
      "ludii", "Connect to Ludii local network interface and play Dots and Boxes");
  cmd->add_option("ludii_port", opts->ludii_port,
         "TCP port Ludii is listening on (1..65535)")
      ->required()
      ->check(CLI::Range(1, 65535));
  cmd->add_option("player_id", opts->player_id,
         "0 for first player (P1), 1 for second player (P2)")
      ->required()
      ->check(CLI::Range(0, 1));

  cmd->add_option("-H,--height", opts->height,
         "Board height (1..7; omit both -H and -W to auto-detect)")
      ->check(CLI::Range(1, 7));
  cmd->add_option("-W,--width", opts->width,
         "Board width (1..7; omit both -H and -W to auto-detect)")
      ->check(CLI::Range(1, 7));
  cmd->add_option("--ai", opts->ai_class,
         "AI class (Negamax_tt_sd2, Negamax_tt, Random)")
      ->check(CLI::IsMember(Ludii_ai_registry::supported_ai_names()));
  cmd->add_option("--ai_tt_size,--tt_size", opts->ai_tt_size, "TT capacity for AI")
      ->check(CLI::NonNegativeNumber);
  cmd->add_option("--time_limit", opts->time_limit_ms,
         "Max thinking time per move in ms (0 = unlimited, default 5000)")
      ->check(CLI::NonNegativeNumber);

  cmd->callback([opts]() {
    const int rc= run(*opts);
    if(rc != 0) std::exit(rc);
  });
}

} // namespace hla_dnb::ludii
