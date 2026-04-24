#pragma once
#include "../game.hpp"
#include "../monitor_stat.hpp"
#include "../order_move.hpp"
#include "../stuckboard_v2.hpp"
#include "../tt_v2.hpp"
#include "ai_global.hpp"
#include <algorithm>
#include <vector>
/*
 */
template<typename Tracker= Dummy_stats> class Negamax_tt_v2_stuckboard_v2 {
private:
  Tracker stats;
  int max_depth;
  TT_v2<Tracker> tt;
  /*
   */
  int evaluate(const Game_state& state) {
    return state.scores[state.current_player] - state.scores[!state.current_player];
  }
  /*
   */
  int negamax(Game_state state, int depth, int alpha, int beta) {
    stats.on_node_visit(depth);
    // 1. End Cond
    if(Game_logic::is_terminal(state)) {
      stats.on_leaf_node();
      return evaluate(state);
    }
    if(depth <= 0) {
      stats.on_leaf_node();
      return evaluate(state);
    }
    // 2. TT lookup
    // TT 儲存 Negamax 分數，不是終局分數。
    int alphaOrig= alpha;
    int current_diff=
        state.scores[state.current_player] - state.scores[!state.current_player];
    TT_out_v2 tt_res;
    // tt.lookup 會寫入 tt_res
    // 只有更深的結果才可信賴
    if(tt.lookup(state, tt_res) && tt_res.depth >= depth) {
      stats.on_tt_useful_hit();
      // 還原終局分數
      int tt_absolute_value= tt_res.value + current_diff;
      if(tt_res.bound == Bound_v2::EXACT) {
        stats.on_leaf_node();
        return tt_absolute_value;
      }
      // cutoff happened, there's stuff not search.
      else if(tt_res.bound == Bound_v2::LOWER) {
        alpha= std::max(alpha, tt_absolute_value);
      }
      // 此局面的分數是我方最優分數，若我方
      else if(tt_res.bound == Bound_v2::UPPER) {
        beta= std::min(beta, tt_absolute_value);
      }
      if(alpha >= beta) {
        stats.on_leaf_node();
        return tt_absolute_value;
      }
    }
    // 3. 獲取走法與 Stuck Board 剪枝
    int best_value= -INF;
    int move_index= 0;
    auto moves= Game_logic::get_legal_moves(state);
    stats.on_stuck_board_check(); // 紀錄進行了一次 Stuck Board 評估嘗試
    if(Stuck_board_v2::is_stuck_board(state)) {
      stats.on_stuck_board_detected();
      stats.on_stuck_board_pruned(moves.size());
      Stuck_board_v2_stats st;
      bool controller;
      // Controller 必能取得的分數, 不包含原有分數
      auto stuck_board_diff=
          Stuck_board_v2::evaluate_stuck_board(state, moves, st, controller);
      // 棋局原有分數
      auto score_diff= stuck_board_diff + state.scores[state.current_player] -
                       state.scores[!state.current_player];
      if(controller == state.current_player) {
        //  不是最優分，但 > 0 時，能保證必勝。
        if(score_diff > 0) {
          // 分數區間: [stuck_board_diff, inf]
          // 至少有 stuck_board_diff
          // 但實際上沒有讓我們搜尋更少節點，奇怪
          TT_out_v2 new_tt;
          new_tt.value= stuck_board_diff;
          new_tt.depth= INF;
          new_tt.bound= Bound_v2::LOWER;
          tt.insert(state, new_tt);
          return score_diff;
        }
        best_value= std::max(best_value, score_diff);
        alpha= std::max(alpha, score_diff);
        if(alpha >= beta) {
          stats.on_ab_cutoff(0, depth);
          moves.clear(); // 剪枝
        }
      }
      // 對方必可以取得此分數
      else {
        if(score_diff < 0) { return score_diff; }
        beta= std::min(beta, score_diff);
        if(alpha >= beta) {
          best_value= beta;
          moves.clear();
        }
      }
    }
    // 4. 走法排序與遞迴展開
    Order_move::deg3012(state, moves);
    if(!moves.empty()) { stats.on_interior_node(depth); }
    for(int move: moves) {
      move_index++;
      stats.on_move_evaluated(depth);
      Game_state next_state= state;
      bool extra_turn= Game_logic::make_move(next_state, move);
      int val;
      if(extra_turn) {
        // Extra turn: 繼續當前玩家的回合，深度不減 (Chain-following)
        val= negamax(next_state, depth, alpha, beta);
      } else {
        // 交替回合: 換對手，視角翻轉，深度減 1
        val= -negamax(next_state, depth - 1, -beta, -alpha);
      }
      if(val > best_value) { best_value= val; }
      if(best_value > alpha) { alpha= best_value; }
      if(alpha >= beta) {
        stats.on_ab_cutoff(move_index, depth);
        break; // Beta Cutoff
      }
    }
    /* 3 possible for negamax a node, s is negamax score.
     * 1. s < a < b (All-Node)(Fail-Low)
     * 已知未來所有 s 滿足 s < a。
     * 已知 -s > -a > -b，節點的 a 是子節點的 -b, b 是 -a，s 是 -s。
     * 節點的 s < a < b 是子節點的 -b < -a < -s，cutoff。
     * (任何-s對於子節點都是無法忍受的，因為節點已能拿到更好的-a分，將剪枝。)
     * 對於任何子節點，都將進入並直接發生剪枝。
     * 最終看到 s < a < b，就能反推出此邏輯。
     * 若子節點深入搜索，可能找到對節點傷害更高的分數，但剪枝。
     * 所以 s 是 UPPER bound, 分數區間 [-inf, s]。
     * 2. a <= s < b (PV-Node)
     * 已知未來所有 s 滿足 s < b，至少一個 s > a。
     * 已知 -s > -b, 至少一個 -s < -a。
     * 節點的 a <= s < b 是子節點的 -b <= -s < -a, no cutoff。
     * 對於節點下任何節點都將滿足此關係，所有節點都需要訪問。
     * 所以 s 是 EXACT, 分數=s
     * 3. a < b <= s (Cut-Node)(Fail-High)
     * 任何 s >= b 節點將立刻剪枝，留下子節點未搜索。
     * 若節點剪枝，後面子節點可能回傳更好的分數。
     * 所以 s 是 LOWER bound，分數區間 [s, inf]
     */
    // 5. Write TT
    TT_out_v2 new_tt;
    // Score to Negamax result
    new_tt.value= best_value - current_diff;
    new_tt.depth= depth;
    if(best_value <= alphaOrig) {
      new_tt.bound= Bound_v2::UPPER;
    } else if(best_value >= beta) {
      new_tt.bound= Bound_v2::LOWER;
    } else {
      new_tt.bound= Bound_v2::EXACT;
    }
    tt.insert(state, new_tt);
    return best_value;
  }
public:
  /*
   */
  Negamax_tt_v2_stuckboard_v2(int depth= 6, size_t tt_capacity= 1000000)
      : max_depth(depth), tt(tt_capacity, &stats) {}
  /*
   */
  const Tracker& get_stats() const { return stats; }
  /*
   */
  int get_best_move(const Game_state& root_state) {
    std::vector<int> moves= Game_logic::get_legal_moves(root_state);
    Order_move::deg3012(root_state, moves);
    stats.on_search_start(max_depth, moves.size());
    int best_move= -1;
    int best_value= -INF;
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
    stats.on_search_end();
    return best_move;
  }
  std::vector<int> get_all_move_values(const Game_state& root_state) {
    auto moves= Game_logic::get_legal_moves(root_state);
    Order_move::deg3012(root_state, moves);
    stats.on_search_start(max_depth, moves.size());
    // 初始化為 -INF，確保不合法的走法不會被誤認為有好分數
    std::vector<int> values(NUM_EDGES, -INF);
    for(int move: moves) {
      Game_state next_state= root_state;
      bool extra_turn= Game_logic::make_move(next_state, move);
      int val;
      // 為了取得每個走法的絕對精確分數，使用全開窗口 [-INF, INF]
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
  /* Find best_move, best value, best path
   */
  Search_result get_search_result(Game_state state) {
    Search_result result;
    result.best_move= -1;
    result.best_score= -INF;
    bool is_first_step= true;
    // 不斷搜索並推進盤面，直到遊戲結束
    while(!Game_logic::is_terminal(state)) {
      std::vector<int> moves= Game_logic::get_legal_moves(state);
      if(moves.empty()) break;
      Order_move::deg3012(state, moves);
      // 只有第一步需要觸發完整的統計 (可依你的需求調整)
      if(is_first_step) { stats.on_search_start(max_depth, moves.size()); }
      int best_move= -1;
      int best_value= -INF;
      int alpha= -INF;
      int beta= INF;
      // 針對當前盤面找尋最優步
      for(int move: moves) {
        Game_state next_state= state;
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
      if(best_move == -1) break; // 防禦性檢查，避免死迴圈
      // 如果是整趟搜索的第一步，記錄下來回傳給外部
      if(is_first_step) {
        result.best_move= best_move;
        result.best_score= best_value;
        stats.on_search_end();
        is_first_step= false;
      }
      // 將找到的最優步加入路徑
      result.best_path.push_back(best_move);
      // 實際走出這一步，推進盤面，準備進行下一輪迴圈的搜索
      Game_logic::make_move(state, best_move);
    }
    return result;
  }
  static void print_search_result(const Search_result& result) {
    std::cout << "=== Search Result ===\n"
              << "Best Move  : " << result.best_move << "\n"
              << "Best Score : " << result.best_score << "\n"
              << "Best Path  : ";
    if(result.best_path.empty()) {
      std::cout << "(empty)\n";
    } else {
      for(size_t i= 0; i < result.best_path.size(); ++i) {
        std::cout << result.best_path[i];
        // 在元素之間印出箭頭，最後一個元素後面不印
        if(i + 1 < result.best_path.size()) { std::cout << " -> "; }
      }
      std::cout << "\n";
    }
    std::cout << "=====================\n";
  }
};
