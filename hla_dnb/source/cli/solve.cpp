#include "hla_dnb/cli/solve.hpp"
#include "hla_dnb/ai/registry.hpp"
#include "hla_dnb/cli/validators.hpp"
#include "hla_dnb/jit/jit.hpp"
#include "hla_dnb/run/run_solve.hpp"
#include <cstdlib>
#include <format>
#include <memory>
#include <string>
namespace hla_dnb::hla_dnb::cli {
struct Solve_args {
  int h= 3;
  int w= 3;
  std::string ai= std::string(ai::AIRegistry::instance().default_name());
  std::string stats_type= "Dummy_stats"; // 改為字串選項
  int ai_tt_size= TT_DEFAULT_CAPACITY;
  std::string edges_bin= "0";
  int relative_score= 0;
  int current_player= 0;
  std::string output_file= "solution.bin";
  uint32_t seed= 42;
};
void register_solve(CLI::App& parent) {
  auto args= std::make_shared<Solve_args>();
  const auto ai_names= ai::AIRegistry::instance().names();
  // 公開命令
  auto* cmd_public=
      parent.add_subcommand("solve", "Solve board using specified AI and export report");
  cmd_public->add_option("-H,--height", args->h, "Board height (1..7)")
      ->required()
      ->check(CLI::Range(BOARD_MIN_DIM, BOARD_MAX_DIM));
  cmd_public->add_option("-W,--width", args->w, "Board width (1..7)")
      ->required()
      ->check(CLI::Range(BOARD_MIN_DIM, BOARD_MAX_DIM));
  cmd_public->add_option("--ai", args->ai, format_ai_help("AI class"))
      ->required()
      ->check(CLI::IsMember(ai_names));
  // 將 --stats 改為接收字串，並提供選項對應
  cmd_public
      ->add_option("--stats", args->stats_type,
          "Stats tracker type (default: Dummy_stats; valid: Dummy_stats, Monitor_stats, "
          "Timing_stats)")
      ->check(CLI::IsMember({ "Dummy_stats", "Monitor_stats", "Timing_stats" }));
  cmd_public
      ->add_option("--tt_size,--ai_tt_size", args->ai_tt_size,
          format_tt_size_help("TT capacity", false))
      ->check(make_tt_size_validator());
  cmd_public
      ->add_option("--edges", args->edges_bin,
          "Initial board edges in binary string (0/1 only, LSB on right, max length "
          "2*H*W+H+W, default: 0)")
      ->check(make_binary_edges_validator());
  cmd_public
      ->add_option("--score", args->relative_score,
          "Initial relative score P1 - P2 (-H*W..H*W, max -49..49, default: 0)")
      ->check(CLI::Range(-MAX_BOARD_BOXES, MAX_BOARD_BOXES));
  cmd_public
      ->add_option(
          "--player", args->current_player, "Initial player (0 = P1, 1 = P2, default: 0)")
      ->check(CLI::Range(0, 1));
  cmd_public->add_option("-o,--out", args->output_file, "Output binary trace file")
      ->required();
  cmd_public->add_option(
      "--seed", args->seed, "Base random seed (uint32 >= 0, default: 42)");
  cmd_public->callback([args]() {
    validate_ai_tt_compatibility("--tt_size", args->ai, args->ai_tt_size);
    const int total_edges= 2 * args->h * args->w + args->h + args->w;
    if(args->edges_bin.size() > static_cast<std::size_t>(total_edges)) {
      throw CLI::ValidationError("--edges",
          std::format("Edges binary string length ({}) exceeds total edges ({}) for "
                      "{}x{} board",
              args->edges_bin.size(), total_edges, args->h, args->w));
    }
    const int total_boxes= args->h * args->w;
    if(std::abs(args->relative_score) > total_boxes) {
      throw CLI::ValidationError("--score",
          std::format("Relative score ({}) out of range [-{}, {}] for {}x{} board",
              args->relative_score, total_boxes, total_boxes, args->h, args->w));
    }
    jit::Jit_board board{ args->h, args->w };
    jit::Jit_ai ai{ args->ai, args->ai_tt_size };
    run::run_solve(board, ai, args->stats_type, args->edges_bin, args->relative_score,
        args->current_player, args->output_file, args->seed);
  });
  // 內部 Worker 命令
  auto* cmd_worker= parent.add_subcommand("_internal_solve", "");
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
} // namespace hla_dnb::hla_dnb::cli
