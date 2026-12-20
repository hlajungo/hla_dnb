#include "hla_dnb/cli/validate.hpp"
#include "hla_dnb/ai/registry.hpp"
#include "hla_dnb/cli/validators.hpp"
#include "hla_dnb/jit/jit.hpp"
#include "hla_dnb/run/run_validate.hpp"
#include <format>
#include <memory>
#include <string>
namespace hla_dnb::hla_dnb::cli {
struct Validate_args {
  int h= 3, w= 4, max_empty_e= 10, num_run= 100;
  uint32_t seed= 42;
  std::string ai1= std::string(ai::AIRegistry::instance().default_name());
  std::string ai2= std::string(ai::AIRegistry::instance().default_name());
  int ai1_tt_size= TT_DEFAULT_CAPACITY; // 獨立 AI1 TT
  int ai2_tt_size= TT_DEFAULT_CAPACITY; // 獨立 AI2 TT
  std::string log_file= "validation_errors.log";
  std::string tag= "";
};
void register_validate(CLI::App& parent) {
  auto args= std::make_shared<Validate_args>();
  const auto ai_names= ai::AIRegistry::instance().names();
  auto* cmd_public= parent.add_subcommand(
      "validate", "Randomly sample and validate two AIs against each other");
  cmd_public->add_option("-H,--height", args->h, "Board height (1..7)")
      ->required()
      ->check(CLI::Range(BOARD_MIN_DIM, BOARD_MAX_DIM));
  cmd_public->add_option("-W,--width", args->w, "Board width (1..7)")
      ->required()
      ->check(CLI::Range(BOARD_MIN_DIM, BOARD_MAX_DIM));
  // AI 1 設定
  cmd_public->add_option("--ai1", args->ai1, format_ai_help("Baseline AI class"))
      ->required()
      ->check(CLI::IsMember(ai_names));
  cmd_public
      ->add_option("--ai1_tt_size", args->ai1_tt_size,
          format_tt_size_help("TT capacity for AI 1", true))
      ->check(make_tt_size_validator());
  // AI 2 設定
  cmd_public->add_option("--ai2", args->ai2, format_ai_help("Test AI class"))
      ->required()
      ->check(CLI::IsMember(ai_names));
  cmd_public
      ->add_option("--ai2_tt_size", args->ai2_tt_size,
          format_tt_size_help("TT capacity for AI 2", true))
      ->check(make_tt_size_validator());
  cmd_public
      ->add_option("-E,--num_max_empty_edge", args->max_empty_e,
          "Max empty edges to sample from (positive int, 1..2*H*W+H+W, max 112 for 7x7)")
      ->required()
      ->check(CLI::Range(1, MAX_BOARD_EDGES));
  cmd_public->add_option(
      "--seed", args->seed, "Base random seed (uint32 >= 0, default: 42)");
  cmd_public
      ->add_option("-n,--num_run", args->num_run,
          "Number of random games to simulate (positive int >= 1, default: 100)")
      ->check(CLI::PositiveNumber);
  cmd_public->add_option("--log", args->log_file,
      "Path to write error logs (default: validation_errors.log)");
  cmd_public->add_option(
      "--tag", args->tag, "Version tag to identify this run in logs (default: empty)");
  cmd_public->callback([args]() {
    validate_ai_tt_compatibility("--ai1_tt_size", args->ai1, args->ai1_tt_size);
    validate_ai_tt_compatibility("--ai2_tt_size", args->ai2, args->ai2_tt_size);
    const int total_edges= 2 * args->h * args->w + args->h + args->w;
    if(args->max_empty_e > total_edges) {
      throw CLI::ValidationError("-E,--num_max_empty_edge",
          std::format("Max empty edges ({}) exceeds total edges ({}) for {}x{} board",
              args->max_empty_e, total_edges, args->h, args->w));
    }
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
} // namespace hla_dnb::hla_dnb::cli
