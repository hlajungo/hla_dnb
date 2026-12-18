#include "hla_dnb/cli/solve.hpp"
#include "hla_dnb/jit/jit.hpp"
#include "hla_dnb/run/run_solve.hpp"
#include <memory>
#include <string>

namespace hla_dnb::cli {

struct Solve_args {
  int h = 3;
  int w = 3;
  std::string ai = "Negamax_tt";
  std::string stats_type = "Dummy_stats"; // 改為字串選項
  int ai_tt_size = 16777216;
  std::string edges_bin = "0";
  int relative_score = 0;
  int current_player = 0;
  std::string output_file = "solution.bin";
  uint32_t seed = 42;
};

void register_solve(CLI::App& parent) {
  auto args = std::make_shared<Solve_args>();
  
  // 公開命令
  auto* cmd_public = parent.add_subcommand("solve", "Solve board using specified AI and export report");
  cmd_public->add_option("-H,--height", args->h, "Board height")->required();
  cmd_public->add_option("-W,--width", args->w, "Board width")->required();
  cmd_public->add_option("--ai", args->ai, "AI class")->required();
  
  // 將 --stats 改為接收字串，並提供選項對應
  cmd_public->add_option("--stats", args->stats_type, "Stats type (e.g., Dummy_stats, Monitor_stats, Timing_stats)")
    ->check(CLI::IsMember({"Dummy_stats", "Monitor_stats", "Timing_stats", "Dummy_stuck_board_stats"})); // 可選：限制允許的字串

  cmd_public->add_option("--tt_size", args->ai_tt_size, "TT capacity");
  cmd_public->add_option("--edges", args->edges_bin, "Initial board edges in Binary string (e.g. 0101)");
  cmd_public->add_option("--score", args->relative_score, "Initial relative score");
  cmd_public->add_option("--player", args->current_player, "Initial player 0/1");
  cmd_public->add_option("-o,--out", args->output_file, "Output binary trace file")->required();
  cmd_public->add_option("--seed", args->seed, "Base random seed");

  cmd_public->callback([args]() {
    jit::Jit_board board{ args->h, args->w };
    jit::Jit_ai ai{ args->ai, args->ai_tt_size };
    run::run_solve(board, ai, args->stats_type, args->edges_bin, args->relative_score,
                   args->current_player, args->output_file, args->seed);
  });

  // 內部 Worker 命令
  auto* cmd_worker = parent.add_subcommand("_internal_solve", "");
  cmd_worker->group("");
  cmd_worker->add_option("--ai", args->ai);
  cmd_worker->add_option("--stats", args->stats_type);
  cmd_worker->add_option("--tt_size", args->ai_tt_size);
  cmd_worker->add_option("--edges", args->edges_bin);
  cmd_worker->add_option("--score", args->relative_score);
  cmd_worker->add_option("--player", args->current_player);
  cmd_worker->add_option("--out", args->output_file);
  cmd_worker->add_option("--seed", args->seed);

  cmd_worker->callback([args]() {
    jit::Jit_ai ai{ args->ai, args->ai_tt_size };
    run::run_solve_internal(ai, args->stats_type, args->edges_bin, args->relative_score,
                            args->current_player, args->output_file, args->seed);
  });
}

} // namespace hla_dnb::cli
