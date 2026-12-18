//#include "hla_dnb/ai/ai_global.hpp"
//#include "hla_dnb/core/position.hpp"
//#include "hla_dnb/monitor/monitor_stats.hpp"
//#include "hla_dnb/run/run_trace.hpp"
//#include "hla_dnb/trace/trace_logger.hpp"
//#include <cstdlib>
//#include <filesystem>
//#include <format>
//#include <iostream>
////
//#include "hla_dnb/ai/negamax_tt.hpp"
//#include "hla_dnb/ai/negamax_tt_sd2.hpp"
//namespace fs= std::filesystem;
//#ifndef HLA_DNB_AI1_CLASS
//#define HLA_DNB_AI1_CLASS Negamax_tt
//#endif
//#ifndef HLA_DNB_AI1_TT_SIZE
//#define HLA_DNB_AI1_TT_SIZE (1 << 24)
//#endif
//using namespace hla_dnb;
//using Trace_AI= ai::HLA_DNB_AI1_CLASS<HLA_DNB_AI1_TT_SIZE, monitor::Trace_stats>;
//namespace hla_dnb::run {
//// 嚴格二進位字串解析，從右至左 (LSB 到 MSB)
//static core::edge_t parse_bin_edges(const std::string& bin_str) {
  //core::edge_t edges= 0;
  //int shift= 0;
  //for(auto it= bin_str.rbegin(); it != bin_str.rend(); ++it) {
    //if(*it == '1') {
      //edges|= ((core::edge_t)1 << shift);
    //} else if(*it != '0') {
      //std::cerr << "[FATAL] Invalid binary character '" << *it << "' in edges string!\n";
      //std::exit(EXIT_FAILURE);
    //}
    //shift++;
  //}
  //return edges;
//}
//void run_trace(jit::Jit_board board, jit::Jit_ai ai, const std::string& edges_bin,
    //int relative_score, int current_player, const std::string& out_file, uint32_t seed) {
  //std::string build_dir= std::format("build_worker_{}", getpid());
  //std::string cache_dir= ".cpm_cache";
  //std::cout << "[TRACE JIT] Compiling specific worker in " << build_dir << "...\n";
  //std::string cmake_config=
      //std::format("cmake -S . -B {} -G Ninja -DHLA_DNB_BOARD_H={} -DHLA_DNB_BOARD_W={} "
                  //"-DHLA_DNB_AI1_TT_SIZE={} -DCPM_SOURCE_CACHE={} -DHLA_DNB_AI1_CLASS={}",
          //build_dir, board.h, board.w, ai.tt_size, cache_dir, ai.name);
  //cmake_config+= " > /dev/null";
  //std::string cmake_build= std::format("cmake --build {} --target dnb_hla", build_dir);
  //std::string run_worker= std::format("./{}/bin/dnb_hla _internal_trace --edges {} "
                                      //"--score {} --player {} --out \"{}\" --seed {}",
      //build_dir, edges_bin, relative_score, current_player, out_file, seed);
  //if(std::system(cmake_config.c_str()) != 0) {
    //std::cerr << "[FATAL] CMake Configure failed!\n";
    //std::exit(EXIT_FAILURE);
  //}
  //if(std::system(cmake_build.c_str()) != 0) {
    //std::cerr << "[FATAL] CMake Build failed!\n";
    //std::exit(EXIT_FAILURE);
  //}
  //std::cout << "[TRACE JIT] Launching tracing worker...\n";
  //std::system(run_worker.c_str());
  //std::cout << "[TRACE JIT] Cleaning up...\n";
  //fs::remove_all(build_dir);
//}
//void run_trace_internal(const std::string& edges_bin, int relative_score,
    //int current_player, const std::string& out_file, uint32_t [>seed<]
//) {
  //std::cout << "==================================================\n";
  //std::cout << "[WORKER START] AI Search Tree Tracing\n";
  //std::cout << "Output File: " << out_file << "\n";
  //std::cout << "==================================================\n";
  //core::Position st;
  //st.edges= parse_bin_edges(edges_bin);
  //st.relative_score= static_cast<core::relative_score_t>(relative_score);
  //st.current_player= current_player;
  //std::cout << "Initial State:\n";
  //st.print_board();
  //trace::Trace_logger logger(out_file);
  //Trace_AI ai;
  //const_cast<monitor::Trace_stats&>(ai.get_stats()).set_logger(&logger);
  //int max_depth= core::Position::get_empty_edge_num(st.edges);
  //std::cout << "Starting full search (Depth: " << max_depth << ")...\n";
  //auto result= ai.get_search_result(st, max_depth, true, false);
  //std::cout << "\n[SUCCESS] Search complete. Tree exported to " << out_file << "\n";
  //std::cout << "Root best score: " << result.best_score << "\n";
//}
//} // namespace hla_dnb::run
