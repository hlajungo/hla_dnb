#include "hla_dnb/cli/trace_tree.hpp"
#include "hla_dnb/jit/jit.hpp"
#include "hla_dnb/run/run_trace_tree.hpp"
#include <memory>
#include <string>
namespace hla_dnb::cli {
struct Trace_tree_args {
  int h= 3, w= 4;
  std::string ai= "Negamax_tt_sd2";
  int ai_tt_size= 16777216;
  std::string edges_bin= "0";
  int relative_score= 0;
  int current_player= 0;
  std::string output_file= "search_tree.bin";
  uint32_t seed= 42;
};
void register_trace_tree(CLI::App& parent) {
  auto args= std::make_shared<Trace_tree_args>();
  auto* cmd_tree_public= parent.add_subcommand(
      "trace_tree", "Export full search tree DAG with masks & visits to binary file");
  cmd_tree_public->add_option("-H,--height", args->h, "Board height")->required();
  cmd_tree_public->add_option("-W,--width", args->w, "Board width")->required();
  cmd_tree_public->add_option("--ai", args->ai, "AI class")->required();
  cmd_tree_public->add_option("--tt_size", args->ai_tt_size, "TT capacity");
  cmd_tree_public->add_option(
      "--edges", args->edges_bin, "Initial board edges in Binary string (e.g. 0101)");
  cmd_tree_public->add_option("--score", args->relative_score, "Initial relative score");
  cmd_tree_public->add_option("--player", args->current_player, "Initial player 0/1");
  cmd_tree_public
      ->add_option("-o,--out", args->output_file, "Output binary trace tree file")
      ->required();
  cmd_tree_public->add_option("--seed", args->seed, "Base random seed");
  cmd_tree_public->callback([args]() {
    jit::Jit_board board{ args->h, args->w };
    jit::Jit_ai ai{ args->ai, args->ai_tt_size };
    run::run_trace_tree(board, ai, args->edges_bin, args->relative_score,
        args->current_player, args->output_file, args->seed);
  });
  auto* cmd_tree_worker= parent.add_subcommand("_internal_trace_tree", "");
  cmd_tree_worker->group("");
  cmd_tree_worker->add_option("--edges", args->edges_bin);
  cmd_tree_worker->add_option("--score", args->relative_score);
  cmd_tree_worker->add_option("--player", args->current_player);
  cmd_tree_worker->add_option("--out", args->output_file);
  cmd_tree_worker->add_option("--seed", args->seed);
  cmd_tree_worker->callback([args]() {
    run::run_trace_tree_internal(args->edges_bin, args->relative_score,
        args->current_player, args->output_file, args->seed);
  });
}
} // namespace hla_dnb::cli
