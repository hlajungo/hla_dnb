#pragma once
#include "../game.hpp"
//#include <algorithm>
#include "../monitor_stat.hpp"
#include "../stuckboard.hpp"
#include <vector>
template<typename Tracker= Dummy_stats> class Negamax_stuckboard {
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
  void order_moves(const Game_state& state, std::vector<int>& moves) {
    std::vector<std::pair<int, int>> scored_moves;
    scored_moves.reserve(moves.size());
    for(int edge: moves) {
      int priority= 0;
      // 檢查該邊影響的格子是否會得分 (相鄰格子 degree == 3)
      bool will_score= false;
      if(edge < NUM_H_EDGES) { // 橫向
        int r= edge / BOARD_W;
        int c= edge % BOARD_W;
        if(r > 0) { // 上格
          if(state.box_degrees[(r - 1) * BOARD_W + c] == 3) will_score= true;
        }
        if(r < BOARD_H) { // 下格
          if(state.box_degrees[r * BOARD_W + c] == 3) will_score= true;
        }
      } else { // 縱向
        int v_idx= edge - NUM_H_EDGES;
        int r= v_idx / (BOARD_W + 1);
        int c= v_idx % (BOARD_W + 1);
        if(c > 0) { // 左格
          if(state.box_degrees[r * BOARD_W + (c - 1)] == 3) will_score= true;
        }
        if(c < BOARD_W) { // 右格
          if(state.box_degrees[r * BOARD_W + c] == 3) will_score= true;
        }
      }
      if(will_score) { priority= 10; }
      scored_moves.push_back({ priority, edge });
    }
    // 穩定排序 (分數高的在前)
    std::stable_sort(scored_moves.begin(), scored_moves.end(),
        [](const auto& a, const auto& b) { return a.first > b.first; });
    for(size_t i= 0; i < moves.size(); ++i) { moves[i]= scored_moves[i].second; }
  }
  // Negamax 核心遞迴
  int negamax(Game_state state, int depth, int alpha, int beta) {
    stats.on_node_visit(depth); // stat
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
    // 第三個剪枝方法，比較慢，放後面
    if(Stuck_board::is_stuck_board(state)) {
      auto score_diff= Stuck_board::evaluate_stuck_board(state, moves);
      if(score_diff > 0) { return score_diff; }
      // If score_diff < 0, then either not controller or controller play can't win.
    }
    order_moves(state, moves);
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
  Negamax_stuckboard(int depth= 6): max_depth(depth) {}
  const Tracker& get_stats() const { return stats; }
  /*
   */
  int get_best_move(const Game_state& root_state) {
    std::vector<int> moves= Game_logic::get_legal_moves(root_state);
    order_moves(root_state, moves);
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
    order_moves(root_state, moves);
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
