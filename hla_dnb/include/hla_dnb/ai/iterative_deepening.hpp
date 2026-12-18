#pragma once
#include "hla_dnb/ai/ai_global.hpp"
#include "hla_dnb/core/position.hpp"
#include <chrono>
#include <utility>

namespace hla_dnb::ai {

template<typename T>
concept Deadline_capable_ai=
    requires(T& ai, std::chrono::steady_clock::time_point tp) {
      ai.set_deadline(tp);
      ai.clear_deadline();
    };

template<typename EngineT>
Search_result search_with_time_limit(EngineT& engine, const core::Position& root_state,
    int max_depth, int time_limit_ms, bool find_all_score= false,
    bool extract_path= false, int* completed_depth_out= nullptr) {
  if(time_limit_ms <= 0) {
    if(completed_depth_out) *completed_depth_out= max_depth;
    return engine.get_search_result(root_state, max_depth, find_all_score, extract_path);
  }

  if constexpr(!Deadline_capable_ai<EngineT>) {
    if(completed_depth_out) *completed_depth_out= max_depth;
    return engine.get_search_result(root_state, max_depth, find_all_score, extract_path);
  } else {
    struct Deadline_guard {
      EngineT& ref;
      ~Deadline_guard() { ref.clear_deadline(); }
    } guard{engine};

    const auto deadline=
        std::chrono::steady_clock::now() + std::chrono::milliseconds(time_limit_ms);
    engine.set_deadline(deadline);

    Search_result best_completed;
    best_completed.best_move= -1;
    best_completed.best_score= -INF;
    best_completed.all_move_scores.assign(core::NUM_EDGES, -INF);
    int completed_depth= 0;

    for(int depth= 1; depth <= max_depth; ++depth) {
      if(depth > 1 && std::chrono::steady_clock::now() >= deadline) { break; }
      try {
        Search_result res=
            engine.get_search_result(root_state, depth, find_all_score, extract_path);
        best_completed= std::move(res);
        completed_depth= depth;
      } catch(const Timeout_exception&) {
        break;
      }
    }

    if(best_completed.best_move == -1) {
      core::edge_t legal= root_state.get_legal_moves();
      if(legal) {
        best_completed.best_move= core::Position::pop_lsb(legal);
        best_completed.best_score= 0;
        best_completed.all_move_scores[best_completed.best_move]= 0;
        if(extract_path) {
          best_completed.best_path.push_back(best_completed.best_move);
        }
      }
    }

    if(completed_depth_out) *completed_depth_out= completed_depth;
    return best_completed;
  }
}

} // namespace hla_dnb::ai
