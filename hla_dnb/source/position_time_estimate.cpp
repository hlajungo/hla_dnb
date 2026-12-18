//#include "hla_dnb/ai/ai_global.hpp"
//#include "hla_dnb/ai/monitor_stats.hpp"
//#include "hla_dnb/core/fixed_vector.hpp"
//#include "hla_dnb/core/position.hpp"
//#include <algorithm>
//#include <chrono>
//#include <fstream>
//#include <iomanip>
//#include <iostream>
//#include <random>
//#include <sstream>
//#include <string>
//#include <vector>
//#ifndef HLA_DNB_AI_CLASS
//#define HLA_DNB_AI_CLASS Negamax_tt
//#endif
//#ifndef HLA_DNB_TT_SIZE
//#define HLA_DNB_TT_SIZE (1 << 24)
//#endif
//#define STR(x) #x
//#define XSTR(x) STR(x)
//using namespace hla_dnb;
//using Solver= ai::HLA_DNB_AI_CLASS<HLA_DNB_TT_SIZE, ai::Dummy_stats>;
//struct Entry {
  //std::string ai_name;
  //int tt_size_mb; // 新增 TT_SIZE_MB
  //int n;
  //int m;
  //int empty_edge;
  //double time_s;
  //int count;
//};
//core::Position generate_board(int target_E, std::mt19937& rng) {
  //core::Position st;
  //st.current_player= 0;
  //int current_empty= core::NUM_EDGES;
  //while(current_empty > target_E) {
    //core::edge_t legal= st.get_legal_moves();
    //if(!legal) break;
    //core::Fixed_vector<int, core::NUM_EDGES> moves;
    //while(legal) { moves.push_back(core::Position::pop_lsb(legal)); }
    //std::uniform_int_distribution<int> dist(0, moves.size() - 1);
    //st.make_move(moves[dist(rng)]);
    //current_empty--;
  //}
  //return st;
//}
//int main(int argc, char** argv) {
  //std::string output_file= "time_estimate.txt";
  //double timeout_minutes= 1.0;
  //for(int i= 1; i < argc; ++i) {
    //std::string arg= argv[i];
    //if(arg == "-o" && i + 1 < argc)
      //output_file= argv[++i];
    //else if(arg == "-b" && i + 1 < argc)
      //timeout_minutes= std::stod(argv[++i]);
  //}
  //std::vector<Entry> entries;
  //std::ifstream infile(output_file);
  //if(infile.is_open()) {
    //std::string line;
    //if(std::getline(infile, line)) {
      //while(std::getline(infile, line)) {
        //if(line.empty()) continue;
        //std::istringstream iss(line);
        //Entry e;
        //// 必須讀入 tt_size_mb
        //if(iss >> e.ai_name >> e.tt_size_mb >> e.n >> e.m >> e.empty_edge >> e.time_s >>
            //e.count) {
          //entries.push_back(e);
        //}
      //}
    //}
    //infile.close();
  //}
  //std::string current_ai= XSTR(HLA_DNB_AI_CLASS);
  //// 粗略估計：Entry 容量 * 單一 TT 節點大小(約16 Bytes) / 1MB
  //int current_tt_mb= (HLA_DNB_TT_SIZE * 16) / (1024 * 1024);
  //std::cout << "[INFO] Starting Evaluation for " << current_ai
            //<< " | TT_SIZE: " << current_tt_mb << " MB" << " | on " << core::BOARD_H
            //<< "x" << core::BOARD_W << " board.\n";
  //for(int E= 1; E <= core::NUM_EDGES; ++E) {
    //int current_count= 0;
    //double current_avg= 0.0;
    //auto it= std::find_if(entries.begin(), entries.end(), [&](const Entry& e) {
      //return e.ai_name == current_ai && e.tt_size_mb == current_tt_mb &&
             //e.n == core::BOARD_H && e.m == core::BOARD_W && e.empty_edge == E;
    //});
    //if(it != entries.end()) {
      //current_count= it->count;
      //current_avg= it->time_s;
    //}
    //uint32_t deterministic_seed= ai::SEED + (E << 16) + current_count;
    //std::mt19937 deterministic_rng(deterministic_seed);
    //core::Position st= generate_board(E, deterministic_rng);
    //if(core::Position::get_edge_num(st.get_legal_moves()) != E) continue;
    //Solver solver;
    //try {
      //solver.set_time_limit(static_cast<int>(timeout_minutes * 60.0));
      //auto start_time= std::chrono::high_resolution_clock::now();
      //solver.get_search_result(st, E, false, false);
      //auto end_time= std::chrono::high_resolution_clock::now();
      //std::chrono::duration<double> diff= end_time - start_time;
      //double elapsed_s= diff.count();
      //if(it != entries.end()) {
        //it->time_s= (current_avg * current_count + elapsed_s) / (current_count + 1);
        //it->count+= 1;
      //} else {
        //entries.push_back(
            //{ current_ai, current_tt_mb, core::BOARD_H, core::BOARD_W, E, elapsed_s, 1 });
      //}
      //std::cout << " -> E = " << E << " | Time: " << elapsed_s << " s\n";
    //} catch(...) {
      //std::cout << "[TIMEOUT] E = " << E << " aborted mid-search due to time limit ("
                //<< timeout_minutes << " min).\n";
      //break;
    //}
  //}
  //// 嚴格排序：AI_NAME -> TT_SIZE_MB -> N -> M -> EMPTY_EDGE
  //std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
    //if(a.ai_name != b.ai_name) return a.ai_name < b.ai_name;
    //if(a.tt_size_mb != b.tt_size_mb) return a.tt_size_mb < b.tt_size_mb;
    //if(a.n != b.n) return a.n < b.n;
    if(a.m != b.m) return a.m < b.m;
    return a.empty_edge < b.empty_edge;
  });
  size_t w_ai= 7, w_tt= 10, w_n= 1, w_m= 1, w_empty= 10, w_time= 6, w_count= 5;
  auto update_w= [](size_t& w, const std::string& s) {
    if(s.length() > w) w= s.length();
  };
  for(const auto& e: entries) {
    update_w(w_ai, e.ai_name);
    update_w(w_tt, std::to_string(e.tt_size_mb));
    update_w(w_n, std::to_string(e.n));
    update_w(w_m, std::to_string(e.m));
    update_w(w_empty, std::to_string(e.empty_edge));
    std::ostringstream ts;
    ts << std::fixed << std::setprecision(6) << e.time_s;
    update_w(w_time, ts.str());
    update_w(w_count, std::to_string(e.count));
  }
  std::ofstream outfile(output_file);
  if(outfile) {
    outfile << std::right << std::setw(w_ai) << "AI_NAME" << " " << std::setw(w_tt)
            << "TT_SIZE_MB" << " " << std::setw(w_n) << "N" << " " << std::setw(w_m)
            << "M" << " " << std::setw(w_empty) << "EMPTY_EDGE" << " "
            << std::setw(w_time) << "TIME_S" << " " << std::setw(w_count) << "COUNT"
            << "\n";
    for(const auto& e: entries) {
      outfile << std::right << std::setw(w_ai) << e.ai_name << " " << std::setw(w_tt)
              << e.tt_size_mb << " " << std::setw(w_n) << e.n << " " << std::setw(w_m)
              << e.m << " " << std::setw(w_empty) << e.empty_edge << " " << std::fixed
              << std::setprecision(6) << std::setw(w_time) << e.time_s << " "
              << std::setw(w_count) << e.count << "\n";
    }
  }
  std::cout << "[INFO] Data saved to " << output_file << ".\n";
  return 0;
}
