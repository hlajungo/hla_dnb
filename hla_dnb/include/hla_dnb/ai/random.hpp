#pragma once
#include "hla_dnb/ai/ai_global.hpp"
#include "hla_dnb/core/fixed_vector.hpp"
#include "hla_dnb/core/position.hpp"
#include "hla_dnb/monitor/dummy_stats.hpp"
#include <chrono>
#include <random>
namespace hla_dnb::ai {
// 帶有 Dummy 模板參數，強行對齊 JIT 巨集的介面簽章
template<size_t TT_CAPACITY= 0, typename Tracker= monitor::Dummy_stats> class Random {
public:
  Random() {}
  // 提供空實作，應付介面呼叫
  const Tracker& get_stats() const {
    static Tracker dummy;
    return dummy;
  }
  bool save_tt_to_disk(const std::string&) const { return true; }
  bool load_tt_from_disk(const std::string&) { return true; }
  void set_time_limit(int) {}
  void clear_time_limit() {}
  Search_result get_search_result(const core::Position& root_state, int depth_limit,
      bool find_all_score= false, bool extract_path= true) {
    Search_result result_data;
    result_data.best_move= -1;
    result_data.best_score= 0; // 隨機 AI 無法評估分數，給 0
    result_data.all_move_scores.assign(core::NUM_EDGES, -INF);
    core::edge_t legal= root_state.get_legal_moves();
    if(!legal) return result_data;
    core::Fixed_vector<int, core::NUM_EDGES> moves;
    while(legal) { moves.push_back(core::Position::pop_lsb(legal)); }
    // 使用高精度時間作為亂數種子，確保每次呼叫都是真隨機
    static std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());
    std::uniform_int_distribution<int> dist(0, moves.size() - 1);
    result_data.best_move= moves[dist(rng)];
    result_data.all_move_scores[result_data.best_move]= 0;
    if(find_all_score) {
      for(int m: moves) result_data.all_move_scores[m]= 0;
    }
    if(extract_path) { result_data.best_path.push_back(result_data.best_move); }
    return result_data;
  }
};
} // namespace hla_dnb::ai
