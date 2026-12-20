#include "hla_dnb/run/run_trace_tree.hpp"
#include "hla_dnb/ai/ai_global.hpp"
#include "hla_dnb/core/position.hpp"
#include "hla_dnb/monitor/monitor.hpp"
#include "hla_dnb/trace/trace_logger.hpp"
#include <cstdlib>
#include <filesystem>
#include <format>
#include <iostream>
#include <unistd.h>
// 必須使用 Negamax_tt_sd2 才能支援 Trace_tree_stats 的追蹤觸發器
#ifndef HLA_DNB_AI1_CLASS
#define HLA_DNB_AI1_CLASS Negamax_tt_sd2
#endif
#ifndef HLA_DNB_AI1_TT_SIZE
#define HLA_DNB_AI1_TT_SIZE (1 << 24)
#endif
namespace fs= std::filesystem;
using namespace hla_dnb;
using Trace_Tree_AI=
    ai::HLA_DNB_AI1_CLASS<HLA_DNB_AI1_TT_SIZE, monitor::Trace_tree_stats>;
namespace hla_dnb::run {
static core::edge_t parse_bin_edges(const std::string& bin_str) {
  core::edge_t edges= 0;
  int shift= 0;
  for(auto it= bin_str.rbegin(); it != bin_str.rend(); ++it) {
    if(*it == '1') {
      edges|= (static_cast<core::edge_t>(1) << shift);
    } else if(*it != '0') {
      std::cerr << "[FATAL] Invalid binary character '" << *it << "' in edges string!\n";
      std::exit(EXIT_FAILURE);
    }
    shift++;
  }
  return edges;
}
void run_trace_tree(jit::Jit_board board, jit::Jit_ai ai, const std::string& edges_bin,
    int relative_score, int current_player, const std::string& out_file, uint32_t seed) {
  const fs::path project_root= jit::resolve_project_root();
  const fs::path build_dir= project_root / std::format("build_worker_{}", getpid());
  const fs::path cache_dir= project_root / ".cpm_cache";
  const fs::path worker_bin= build_dir / "bin" / "hla_dnb";
  std::cout << "[TRACE TREE JIT] Compiling specific worker in " << build_dir << "...\n";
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
      std::format("\"{}\" _internal_trace_tree --edges \"{}\" --score {} --player {} "
                  "--out \"{}\" --seed {}",
          worker_bin.string(), edges_bin, relative_score, current_player, out_file, seed);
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
  std::cout << "[TRACE TREE JIT] Launching tracing worker...\n";
  std::system(run_worker.c_str());
  std::cout << "[TRACE TREE JIT] Cleaning up...\n";
  fs::remove_all(build_dir);
}
void run_trace_tree_internal(const std::string& edges_bin, int relative_score,
    int current_player, const std::string& out_file, uint32_t /*seed*/) {
  std::cout << "==================================================\n";
  std::cout << "[WORKER START] AI Full Search Tree Tracing\n";
  std::cout << "Output File: " << out_file << "\n";
  std::cout << "==================================================\n";
  core::Position st;
  st.edges= parse_bin_edges(edges_bin);
  st.relative_score= static_cast<core::relative_score_t>(relative_score);
  st.current_player= current_player;
  std::cout << "Initial State:\n";
  st.print_board();
  trace::Trace_tree_logger logger(out_file);
  Trace_Tree_AI ai;
  // 呼叫 non-const get_stats()，順利取得可修改的 reference 綁定 logger
  ai.get_stats().set_logger(&logger);
  int max_depth= core::Position::get_empty_edge_num(st.edges);
  std::cout << "Starting full search (Depth: " << max_depth << ")...\n";
  auto result= ai.get_search_result(st, max_depth, true, true);
  std::cout << "\n[SUCCESS] Search complete. Full tree exported to " << out_file << "\n";
  std::cout << "Root best score: " << result.best_score << "\n";
}
} // namespace hla_dnb::run
