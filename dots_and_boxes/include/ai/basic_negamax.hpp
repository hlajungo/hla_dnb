#pragma once
#include "../game.hpp"
//#include <algorithm>
#include "../monitor_stat.hpp"
#include <vector>
template<typename Tracker= Dummy_stats> class Basic_negamax {
private:
  Tracker stats;
  int max_depth;
  // 啟發式評估：永遠返回 "當前 state.current_player" 的優勢分數
  int evaluate(const Game_state& state) {
    int p= state.current_player;
    int opp= !p;
    int diff= state.scores[p] - state.scores[opp];
    return diff;
  }
  // Basic_negamax 核心遞迴
  int negamax(Game_state state, int depth, int alpha, int beta) {
    stats.on_node_visit(depth);
    // 1. 終止條件
    if(Game_logic::is_terminal(state)) {
      int p= state.current_player;
      int opp= !p;
      int diff= state.scores[p] - state.scores[opp];
      return diff;
    }
    if(depth <= 0) { return evaluate(state); }
    // 2. 獲取並排序走法
    auto moves= Game_logic::get_legal_moves(state);
    if(!moves.empty()) {
      stats.on_interior_node(depth); // stat
    }
    int best_value= -INF;
    int move_index= 0;
    // 3. 遍歷走法
    for(int move: moves) {
      move_index++;                   // stat
      stats.on_move_evaluated(depth); // stat
      Game_state next_state= state;
      bool extra_turn= Game_logic::make_move(next_state, move);
      int val;
      if(extra_turn) {
        val= negamax(next_state, depth, alpha, beta);
      } else {
        val= -negamax(next_state, depth - 1, -beta, -alpha);
      }
      if(val > best_value) { best_value= val; }
      if(best_value > alpha) { alpha= best_value; }
      if(alpha >= beta) {
        stats.on_ab_cutoff(move_index, depth); // stat
        break;
      }
    }
    return best_value;
  }
public:
  Basic_negamax(int depth= 6): max_depth(depth) {}
  const Tracker& get_stats() const { return stats; }
  /*
   */
  int get_best_move(const Game_state& root_state) {
    std::vector<int> moves= Game_logic::get_legal_moves(root_state);
    stats.on_search_start(max_depth, moves.size()); // stat
    int best_move= -1;
    int best_value= -INF;
    // 根節點的 Alpha-Beta 初始值
    int alpha= -INF;
    int beta= INF;
    for(int move: moves) {
      Game_state next_state= root_state;
      bool extra_turn= Game_logic::make_move(next_state, move);
      int val;
      if(extra_turn) {
        val= negamax(next_state, max_depth, alpha, beta);
      } else {
        val= -negamax(next_state, max_depth - 1, -beta, -alpha);
      }
      if(val > best_value) {
        best_value= val;
        best_move= move;
      }
      if(val > alpha) { alpha= val; }
    }
    stats.on_search_end(); // stat
    return best_move;
  }
  std::vector<int> get_all_move_values(const Game_state& root_state) {
    auto moves= Game_logic::get_legal_moves(root_state);
    stats.on_search_start(max_depth, moves.size()); // stat
    std::vector<int> values(NUM_EDGES, INF);
    for(int move: moves) {
      Game_state next_state= root_state;
      bool extra_turn= Game_logic::make_move(next_state, move);
      int val;
      if(extra_turn) {
        val= negamax(next_state, max_depth, -INF, INF);
      } else {
        val= -negamax(next_state, max_depth - 1, -INF, INF);
      }
      values[move]= val;
    }
    stats.on_search_end();
    return values;
  }
};
