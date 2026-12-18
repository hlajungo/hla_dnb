#pragma once
#include "../Game_state.hpp"
#include "../Monitor_stats.hpp"
#include "ai_global.hpp"
#include <vector>
// 使用樣板參數 Tracker，預設為沒有開銷的 Dummy_stats
template<typename Tracker= Dummy_stats> class Negamax {
private:
  int max_depth;
  Tracker stats; // 實例化監控模組
  int evaluate(const Game_state& state) {
    return state.scores[state.current_player] - state.scores[!state.current_player];
  }
  int negamax(Game_state state, int depth, int alpha, int beta) {
    // [Hook] 紀錄節點訪問與達到的最深深度
    stats.on_node_visit(depth);
    // 1. 終止條件
    if(game_logic::is_terminal(state)) {
      stats.on_leaf_node(); // [Hook] 終局葉節點
      return evaluate(state);
    }
    if(depth <= 0) {
      stats.on_leaf_node(); // [Hook] 深度耗盡的葉節點
      return evaluate(state);
    }
    // [Hook] 如果沒被 return，代表這是一個內部節點 (Interior Node)
    stats.on_interior_node(depth);
    int best_value= -INF;
    int move_index= 0; // 用於追蹤是第幾個 move 發生 Cutoff
    auto moves= game_logic::get_legal_moves(state);
    for(int move: moves) {
      move_index++;
      stats.on_move_evaluated(depth); // [Hook] 評估了一個步法
      Game_state next_state= state;
      bool extra_turn= game_logic::make_move(next_state, move);
      int val;
      if(extra_turn) {
        val= negamax(next_state, depth, alpha, beta);
      } else {
        val= -negamax(next_state, depth - 1, -beta, -alpha);
      }
      if(val > best_value) { best_value= val; }
      if(best_value > alpha) { alpha= best_value; }
      if(alpha >= beta) {
        // [Hook] 發生 Alpha-Beta 剪枝，紀錄在哪個 move index 觸發
        stats.on_ab_cutoff(move_index, depth);
        break;
      }
    }
    return best_value;
  }
public:
  Negamax(int depth= 6): max_depth(depth) {}
  // 取得 Tracker 的 const 參照，讓外部可以呼叫 print()
  const Tracker& get_stats() const { return stats; }
  ai_global::Search_result get_search_result(
      const Game_state& root_state, bool find_all_scores= false) {
    ai_global::Search_result result;
    result.best_move= -1;
    result.best_score= -INF;
    result.all_move_scores.assign(NUM_EDGES, -INF);
    std::vector<int> moves= game_logic::get_legal_moves(root_state);
    // [Hook] 搜尋開始，重置數據並啟動計時器
    stats.on_search_start(max_depth, moves.size());
    if(moves.empty()) {
      stats.on_search_end(); // [Hook] 防呆結束
      return result;
    }
    int best_move= -1;
    int best_value= -INF;
    int alpha= -INF;
    int beta= INF;
    int move_index= 0;
    for(int move: moves) {
      move_index++;
      Game_state next_state= root_state;
      bool extra_turn= game_logic::make_move(next_state, move);
      int val;
      int current_alpha= find_all_scores ? -INF : alpha;
      int current_beta= find_all_scores ? INF : beta;
      if(extra_turn) {
        val= negamax(next_state, max_depth, current_alpha, current_beta);
      } else {
        val= -negamax(next_state, max_depth - 1, -current_beta, -current_alpha);
      }
      result.all_move_scores[move]= val;
      if(val > best_value) {
        best_value= val;
        best_move= move;
      }
      if(!find_all_scores && val > alpha) { alpha= val; }
      // Root 層的提早結束判斷 (通常 find_all_scores 開啟時不會進來)
      if(alpha >= beta) {
        stats.on_ab_cutoff(move_index, max_depth);
        break;
      }
    }
    // [Hook] 搜尋結束，停止計時器
    stats.on_search_end();
    result.best_move= best_move;
    result.best_score= best_value;
    return result;
  }
};
