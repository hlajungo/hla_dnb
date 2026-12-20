#include "hla_dnb/run/run_validate.hpp"
#include "hla_dnb/ai/ai_global.hpp"
#include "hla_dnb/core/fixed_vector.hpp"
#include "hla_dnb/core/position.hpp"
#include "hla_dnb/monitor/monitor_stats.hpp"
// 必須引入所有可能被實例化的 AI 引擎！否則編譯器怎麼找得到宣告！
#include "hla_dnb/ai/negamax_tt.hpp"
#include "hla_dnb/ai/negamax_tt_sd2.hpp"
#include "hla_dnb/ai/random.hpp"
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <random>
#include <unistd.h>
#include <vector>
namespace fs= std::filesystem;
// JIT 巨集對齊
#ifndef PROJECT_ROOT_DIR
#define PROJECT_ROOT_DIR "."
#endif
#ifndef HLA_DNB_AI1_CLASS
#define HLA_DNB_AI1_CLASS Negamax_tt
#endif
#ifndef HLA_DNB_AI2_CLASS
#define HLA_DNB_AI2_CLASS Negamax_tt
#endif
#ifndef HLA_DNB_AI1_TT_SIZE
#define HLA_DNB_AI1_TT_SIZE (1 << 24)
#endif
#ifndef HLA_DNB_AI2_TT_SIZE
#define HLA_DNB_AI2_TT_SIZE (1 << 24)
#endif
using namespace hla_dnb;
// 使用巨集取代寫死的常數，釋放 JIT 威力！
using AI1= ai::HLA_DNB_AI1_CLASS<HLA_DNB_AI1_TT_SIZE, monitor::Dummy_stats>;
using AI2= ai::HLA_DNB_AI2_CLASS<HLA_DNB_AI2_TT_SIZE, monitor::Dummy_stats>;
namespace hla_dnb::run {
void run_validate(jit::Jit_board board, jit::Jit_ai ai1, jit::Jit_ai ai2,
    int num_max_empty_e, int num_run, const std::string& log_file, uint32_t seed,
    const std::string& tag) {
  const fs::path project_root= jit::resolve_project_root();
  const fs::path build_dir= project_root / std::format("build_worker_{}", getpid());
  const fs::path cache_dir= project_root / ".cpm_cache";
  const fs::path worker_bin= build_dir / "bin" / "hla_dnb";
  std::cout << "[VALIDATE JIT] Compiling specific worker in " << build_dir << "...\n";
  std::string cmake_config= std::format(
      "cmake -S \"{}\" -B \"{}\" -G Ninja -DBUILD_TESTING=OFF -DHLA_DNB_BOARD_H={} "
      "-DHLA_DNB_BOARD_W={} -DHLA_DNB_AI1_TT_SIZE={} -DHLA_DNB_AI2_TT_SIZE={} "
      "-DCPM_SOURCE_CACHE=\"{}\" -DHLA_DNB_AI1_CLASS={} -DHLA_DNB_AI2_CLASS={}",
      project_root.string(), build_dir.string(), board.h, board.w, ai1.tt_size,
      ai2.tt_size, cache_dir.string(), ai1.name, ai2.name);
  cmake_config+= " > /dev/null";
  std::string cmake_build=
      std::format("cmake --build \"{}\" --target hla_dnb", build_dir.string());
  std::string run_worker=
      std::format("\"{}\" _internal_validate -E {} --num_run {} --log \"{}\" --seed {} "
                  "--tag \"{}\"",
          worker_bin.string(), num_max_empty_e, num_run, log_file, seed, tag);
  if(std::system(cmake_config.c_str()) != 0) {
    std::cerr << "[FATAL] CMake Configure failed!\n";
    std::error_code ec;
    fs::remove_all(build_dir, ec);
    std::exit(EXIT_FAILURE);
  }
  if(std::system(cmake_build.c_str()) != 0) {
    std::cerr << "[FATAL] CMake Build failed!\n";
    std::error_code ec;
    fs::remove_all(build_dir, ec);
    std::exit(EXIT_FAILURE);
  }
  std::cout << "[VALIDATE JIT] Launching worker...\n";
  std::system(run_worker.c_str());
  std::cout << "[VALIDATE JIT] Cleaning up...\n";
  fs::remove_all(build_dir);
}
//
static void find_minimal_mismatch(core::Position st, AI1& ai1, AI2& ai2, int depth) {
  std::cerr << "\n========== [MISMATCH TRACE DEPTH: " << depth << "] ==========\n";
  st.print_board();
  auto r1= ai1.get_search_result(st, depth, true, false);
  auto r2= ai2.get_search_result(st, depth, true, false);
  std::cerr << "Root Score -> AI_1: " << r1.best_score << " | AI_2: " << r2.best_score
            << "\n";
  if(r1.best_score == r2.best_score) {
    std::cerr
        << "[STOP] Scores match here. Discrepancy was created at the parent node.\n";
    return;
  }
  core::edge_t legal= st.get_legal_moves();
  int dive_move= -1;
  while(legal) {
    int m= core::Position::pop_lsb(legal);
    if(r1.all_move_scores[m] != r2.all_move_scores[m]) {
      std::cerr << " -> [DIFF] Move " << m << " | AI_1: " << r1.all_move_scores[m]
                << " | AI_2: " << r2.all_move_scores[m] << "\n";
      if(dive_move == -1) dive_move= m;
    }
  }
  if(dive_move != -1) {
    std::cerr << ">>> Diving into Move " << dive_move << " >>>\n";
    core::Position next_st= st;
    int pt= next_st.make_move(dive_move);
    find_minimal_mismatch(next_st, ai1, ai2, (pt > 0) ? depth : depth - 1);
  } else {
    std::cerr << "\n[MINIMAL FOUND] No children have different scores!\n";
  }
}
static double compute_weight_nCr(int n, int r) {
  if(r < 0 || r > n) return 0.0;
  if(r == 0 || r == n) return 1.0;
  if(r > n / 2) r= n - r;
  double res= 1.0;
  for(int k= 1; k <= r; ++k) { res= res * (n - k + 1) / k; }
  return res;
}
void run_validate_internal(int num_max_empty_e, int num_run, const std::string& log_file,
    uint32_t seed, const std::string& tag) {
  std::cout << "==================================================\n";
  std::cout << "[WORKER START] AI1 vs AI2 Validation (Combinatorial Weighted Sampling)\n";
  std::cout << "Max Empty E: " << num_max_empty_e << " | Base Seed: " << seed
            << " | Runs: " << num_run << "\n";
  std::cout << "Version Tag: " << (tag.empty() ? "NONE" : tag) << "\n";
  std::cout << "==================================================\n";
  std::vector<double> weights(num_max_empty_e + 1, 0.0);
  for(int e= 1; e <= num_max_empty_e; ++e) {
    weights[e]= compute_weight_nCr(core::NUM_EDGES, e);
  }
  std::discrete_distribution<int> dist_E(weights.begin(), weights.end());
  AI1 ai1;
  AI2 ai2;
  int pass_count= 0;
  for(int i= 0; i < num_run; ++i) {
    uint32_t current_seed= seed + i;
    std::mt19937 rng(current_seed);
    int target_E= dist_E(rng);
    core::Position st;
    st.current_player= 0;
    int current_empty= core::NUM_EDGES;
    while(current_empty > target_E) {
      core::edge_t legal= st.get_legal_moves();
      if(!legal) break;
      core::Fixed_vector<int, core::NUM_EDGES> moves;
      while(legal) { moves.push_back(core::Position::pop_lsb(legal)); }
      std::uniform_int_distribution<int> dist_move(0, moves.size() - 1);
      st.make_move(moves[dist_move(rng)]);
      current_empty--;
    }
    if(current_empty != target_E) {
      std::cerr << "[ERROR] Seed " << current_seed
                << " Cannot reach target E=" << target_E << "\n";
      continue;
    }
    auto result1= ai1.get_search_result(st, target_E, false, false);
    auto result2= ai2.get_search_result(st, target_E, false, false);
    if(result1.best_score != result2.best_score) {
      std::cerr << "\n[FAILED] Mismatch detected on Run " << (i + 1)
                << " | Seed: " << current_seed << " | Sampled E: " << target_E << "\n";
      find_minimal_mismatch(st, ai1, ai2, target_E);
      if(!log_file.empty()) {
        std::ofstream out(log_file, std::ios::app);
        if(out) {
          out << "[TAG:" << (tag.empty() ? "N/A" : tag) << "] [SEED:" << current_seed
              << "] [H:" << core::BOARD_H << "] [W:" << core::BOARD_W
              << "] [E:" << target_E << "] [0x" << std::hex;
          if constexpr(sizeof(core::edge_t) > 8) {
            uint64_t hi= static_cast<uint64_t>(st.edges >> 64);
            if(hi) out << hi << std::setw(16) << std::setfill('0');
          }
          out << static_cast<uint64_t>(st.edges) << std::dec << std::setfill(' ')
              << "] [AI1:" << result1.best_score << "] [AI2:" << result2.best_score
              << "]\n";
        }
      }
      std::exit(EXIT_FAILURE);
    }
    pass_count++;
    if((i + 1) % 10 == 0 || i == num_run - 1) {
      std::cout << "[PROGRESS] " << pass_count << "/" << num_run << " cases passed.\n";
    }
  }
  std::cout << "\n[SUCCESS] All " << pass_count << " test cases passed flawlessly.\n";
}
} // namespace hla_dnb::run
