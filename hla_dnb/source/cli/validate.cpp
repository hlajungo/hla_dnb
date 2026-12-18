#include "hla_dnb/cli/validate.hpp"
#include "hla_dnb/jit/jit.hpp"
#include "hla_dnb/run/run_validate.hpp"
#include <memory>
#include <string>
namespace hla_dnb::cli {
struct Validate_args {
  int h= 3, w= 4, max_empty_e= 10, num_run= 100;
  uint32_t seed= 42;
  std::string ai1= "Negamax_tt", ai2= "Negamax_tt_sd2";
  int ai1_tt_size= 16777216; // 獨立 AI1 TT
  int ai2_tt_size= 16777216; // 獨立 AI2 TT
  std::string log_file= "validation_errors.log";
  std::string tag= "";
};
void register_validate(CLI::App& parent) {
  auto args= std::make_shared<Validate_args>();
  auto* cmd_public= parent.add_subcommand(
      "validate", "Randomly sample and validate two AIs against each other");
  cmd_public->add_option("-H,--height", args->h, "Board height")->required();
  cmd_public->add_option("-W,--width", args->w, "Board width")->required();
  // AI 1 設定
  cmd_public->add_option("--ai1", args->ai1, "Baseline AI class")->required();
  cmd_public->add_option("--ai1_tt_size", args->ai1_tt_size, "TT capacity for AI 1");
  // AI 2 設定
  cmd_public->add_option("--ai2", args->ai2, "Test AI class")->required();
  cmd_public->add_option("--ai2_tt_size", args->ai2_tt_size, "TT capacity for AI 2");
  cmd_public
      ->add_option(
          "-E,--num_max_empty_edge", args->max_empty_e, "Max empty edges to sample from")
      ->required();
  cmd_public->add_option("--seed", args->seed, "Base random seed");
  cmd_public->add_option(
      "-n,--num_run", args->num_run, "Number of random games to simulate");
  cmd_public->add_option("--log", args->log_file, "Path to write error logs");
  cmd_public->add_option("--tag", args->tag, "Version tag to identify this run in logs");
  cmd_public->callback([args]() {
    jit::Jit_board board{ args->h, args->w };
    // 分別塞入各自的 TT Size
    jit::Jit_ai a1{ args->ai1, args->ai1_tt_size };
    jit::Jit_ai a2{ args->ai2, args->ai2_tt_size };
    run::run_validate(board, a1, a2, args->max_empty_e, args->num_run, args->log_file,
        args->seed, args->tag);
  });
  auto* cmd_worker= parent.add_subcommand("_internal_validate", "");
  cmd_worker->group("");
  cmd_worker->add_option("-E,--num_max_empty_edge", args->max_empty_e);
  cmd_worker->add_option("--seed", args->seed);
  cmd_worker->add_option("--num_run", args->num_run);
  cmd_worker->add_option("--log", args->log_file);
  cmd_worker->add_option("--tag", args->tag);
  cmd_worker->callback([args]() {
    run::run_validate_internal(
        args->max_empty_e, args->num_run, args->log_file, args->seed, args->tag);
  });
}
} // namespace hla_dnb::cli
