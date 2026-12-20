#include "hla_dnb/run/run_solve.hpp"
#include "hla_dnb/ai/ai_global.hpp"
#include "hla_dnb/core/position.hpp"
#include "hla_dnb/monitor/monitor.hpp"
#include <cstdlib>
#include <filesystem>
#include <format>
#include <iostream>
#include <unistd.h>
// 引入所有可能用到的 AI 類別標頭檔，確保編譯期能正確具現化
#include "hla_dnb/ai/negamax_tt.hpp"
#include "hla_dnb/ai/negamax_tt_sd2.hpp"
namespace fs= std::filesystem;
// JIT 巨集對齊與 fallback
#ifndef PROJECT_ROOT_DIR
#define PROJECT_ROOT_DIR "."
#endif
#ifndef HLA_DNB_AI1_CLASS
#define HLA_DNB_AI1_CLASS Negamax_tt
#endif
#ifndef HLA_DNB_AI1_TT_SIZE
#define HLA_DNB_AI1_TT_SIZE (1 << 24)
#endif
using namespace hla_dnb;
// 根據編譯期注入的 AI 類別與 TT 大小建立別名
using Solve_AI_Dummy= ai::HLA_DNB_AI1_CLASS<HLA_DNB_AI1_TT_SIZE, monitor::Dummy_stats>;
using Solve_AI_Monitor=
    ai::HLA_DNB_AI1_CLASS<HLA_DNB_AI1_TT_SIZE, monitor::Monitor_stats>;
using Solve_AI_Timing= ai::HLA_DNB_AI1_CLASS<HLA_DNB_AI1_TT_SIZE, monitor::Timing_stats>;
namespace hla_dnb::run {
// 嚴格二進位字串解析，從右至左 (LSB 到 MSB)
static core::edge_t parse_bin_edges(const std::string& bin_str) {
  core::edge_t edges= 0;
  int shift= 0;
  for(auto it= bin_str.rbegin(); it != bin_str.rend(); ++it) {
    if(*it == '1') {
      edges|= ((core::edge_t)1 << shift);
    } else if(*it != '0') {
      std::cerr << "[FATAL] Invalid binary character '" << *it << "' in edges string!\n";
      std::exit(EXIT_FAILURE);
    }
    shift++;
  }
  return edges;
}
void run_solve(jit::Jit_board board, jit::Jit_ai ai, const std::string& stats_type,
    const std::string& edges_bin, int relative_score, int current_player,
    const std::string& out_file, uint32_t seed) {
  const fs::path project_root= jit::resolve_project_root();
  const fs::path build_dir= project_root / std::format("build_worker_{}", getpid());
  const fs::path cache_dir= project_root / ".cpm_cache";
  const fs::path worker_bin= build_dir / "bin" / "hla_dnb";
  std::cout << "[SOLVE JIT] Compiling specific worker in " << build_dir << "...\n";
  std::string cmake_config= std::format(
      "cmake -S \"{}\" -B \"{}\" -G Ninja -DBUILD_TESTING=OFF -DHLA_DNB_BOARD_H={} "
      "-DHLA_DNB_BOARD_W={} -DHLA_DNB_AI1_TT_SIZE={} -DCPM_SOURCE_CACHE=\"{}\" "
      "-DHLA_DNB_AI1_CLASS={}",
      project_root.string(), build_dir.string(), board.h, board.w, ai.tt_size,
      cache_dir.string(), ai.name);
  cmake_config+= " > /dev/null";
  std::string cmake_build=
      std::format("cmake --build \"{}\" --target hla_dnb", build_dir.string());
  std::string run_worker=
      std::format("\"{}\" _internal_solve --ai {} --stats {} --tt_size {} --edges \"{}\" "
                  "--score {} --player {} --out \"{}\" --seed {}",
          worker_bin.string(), ai.name, stats_type, ai.tt_size, edges_bin, relative_score,
          current_player, out_file, seed);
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
  std::cout << "[SOLVE JIT] Launching solving worker...\n";
  std::system(run_worker.c_str());
  std::cout << "[SOLVE JIT] Cleaning up...\n";
  fs::remove_all(build_dir);
}
void run_solve_internal(jit::Jit_ai /*ai*/, const std::string& stats_type,
    const std::string& edges_bin, int relative_score, int current_player,
    const std::string& out_file, uint32_t /*seed*/) {
  std::cout << "==================================================\n";
  std::cout << "[WORKER START] AI Board Solving & Reporting\n";
  std::cout << "Stats Type : " << stats_type << "\n";
  std::cout << "Output File: " << out_file << "\n";
  std::cout << "==================================================\n";
  core::Position st;
  st.edges= parse_bin_edges(edges_bin);
  st.relative_score= static_cast<core::relative_score_t>(relative_score);
  st.current_player= current_player;
  std::cout << "Initial State:\n";
  st.print_board();
  int max_depth= core::Position::get_empty_edge_num(st.edges);
  std::cout << "Starting solve search (Depth: " << max_depth << ")...\n";
  // 根據傳入的 stats_type 決定具現化哪一種統計型別的 AI，並執行搜尋與列印報告
  if(stats_type == "Monitor_stats") {
    Solve_AI_Monitor solver_ai;
    auto result= solver_ai.get_search_result(st, max_depth, true, false);
    std::cout << "\n[SUCCESS] Solve complete.\n";
    std::cout << "Best score: " << result.best_score << "\n";
    solver_ai.get_stats().print();
  } else if(stats_type == "Timing_stats") {
    Solve_AI_Timing solver_ai;
    auto result= solver_ai.get_search_result(st, max_depth, true, false);
    std::cout << "\n[SUCCESS] Solve complete.\n";
    std::cout << "Best score: " << result.best_score << "\n";
    solver_ai.get_stats().print();
  } else {
    // 預設或 Dummy_stats
    Solve_AI_Dummy solver_ai;
    auto result= solver_ai.get_search_result(st, max_depth, true, false);
    std::cout << "\n[SUCCESS] Solve complete.\n";
    std::cout << "Best score: " << result.best_score << "\n";
  }
}
} // namespace hla_dnb::run
