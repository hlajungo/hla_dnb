#pragma once
#include "../board_isomorhpic.hpp"
#include "../game.hpp"
#include "../monitor_stat.hpp"
#include "../order_move.hpp"
#include "../stuckboard_v2.hpp"
#include "../tt_isomorhpic.hpp"
#include "../tt_v3.hpp"
#include "ai_global.hpp"
#include <algorithm>
#include <iostream>
#include <vector>
template<typename Tracker= Dummy_stats> class Negamax_tt_v3_stuckboard_v2_isomorphic_v2 {
private:
  Tracker stats;
  int max_depth;
  TT_v3<Tracker> tt;
  /*
   */
  int evaluate(const Game_state& state) {
    return state.scores[state.current_player] - state.scores[!state.current_player];
  }
  /*
   */
  int negamax(Game_state state, int depth, int alpha, int beta) {
    //Game_logic::print_board(state);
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
    // 取得老大的狀態 (Canonical State)
    Game_state canonical_state= TT_isomorphic::get_canonical_state(state);
    TT_out_v3 tt_res;
    //tt.lookup 會寫入 tt_res
    // 只有更深的結果才可信賴
    if(tt.lookup(canonical_state, tt_res) && tt_res.depth >= depth) {
      stats.on_tt_useful_hit();
      // 還原終局分數
      int tt_absolute_value= tt_res.value + current_diff;
      if(tt_res.bound == Bound_v3::EXACT) {
        stats.on_leaf_node();
        return tt_absolute_value;
      } else if(tt_res.bound == Bound_v3::LOWER) {
        alpha= std::max(alpha, tt_absolute_value);
      } else if(tt_res.bound == Bound_v3::UPPER) {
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
        // 不是最優分，但 > 0 時，能保證必勝。
        // 即使能剪枝更多，但我們要最優分數，所以去除此優化。
        //if(score_diff > 0) {
        // 分數區間: [stuck_board_diff, inf]
        // 至少有 stuck_board_diff
        // 但實際上沒有讓我們搜尋更少節點，奇怪
        //TT_out_v3 new_tt;
        //new_tt.value= stuck_board_diff;
        //new_tt.depth= INF;
        //new_tt.bound= Bound_v3::LOWER;
        //tt.insert(state, new_tt);
        //return score_diff;
        //}
        best_value= std::max(best_value, score_diff);
        alpha= std::max(alpha, score_diff);
        if(alpha >= beta) {
          stats.on_ab_cutoff(0, depth);
          moves.clear(); // 剪枝
        }
      }
      // 對方必可以取得此分數
      else {
        //if(score_diff < 0) { return score_diff; }
        beta= std::min(beta, score_diff);
        if(alpha >= beta) {
          best_value= beta;
          moves.clear();
        }
      }
    }
    // 4. 走法排序與遞迴展開
    Board_isomorphic::filter_moves(state, moves);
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
    // 不儲存剩下 [0, 4] 空邊
    //int num_empty_edge= NUM_EDGES - state.edges.count();
    //if(num_empty_edge > 5) {
    TT_out_v3 new_tt;
    // Score to Negamax result
    new_tt.value= best_value - current_diff;
    new_tt.depth= depth;
    if(best_value <= alphaOrig) {
      new_tt.bound= Bound_v3::UPPER;
    } else if(best_value >= beta) {
      new_tt.bound= Bound_v3::LOWER;
    } else {
      new_tt.bound= Bound_v3::EXACT;
    }
    tt.insert(canonical_state, new_tt);
    return best_value;
  }
public:
  Negamax_tt_v3_stuckboard_v2_isomorphic_v2(int depth= 6, size_t tt_capacity= 1000000)
      : max_depth(depth), tt(tt_capacity, &stats) {}
  const Tracker& get_stats() const { return stats; }
  /*
   */
  // 整合後的主力 API
  Search_result get_best_score(
      const Game_state& root_state, bool find_all_scores= false) {
    Search_result result;
    result.best_move= -1;
    result.best_score= -INF;
    result.all_move_scores.assign(NUM_EDGES, -INF); // 預設為 -INF
    std::vector<int> moves= Game_logic::get_legal_moves(root_state);
    stats.on_search_start(max_depth, moves.size());
    if(moves.empty()) return result;
    Board_isomorphic::filter_moves(root_state, moves);
    Order_move::deg3012(root_state, moves);
    int best_move= -1;
    int best_value= -INF;
    int alpha= -INF;
    int beta= INF;
    for(int move: moves) {
      Game_state next_state= root_state;
      bool extra_turn= Game_logic::make_move(next_state, move);
      int val;
      // 如果使用者想拿到「每個步法」的精確分數，就不能用 Alpha-Beta 視窗去剪裁其他分支
      // 必須用 [-INF, INF] 強制完整搜索該分支 (對應舊的 get_all_move_values)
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
      // 只有在非全域搜索模式下，才更新 alpha 進行剪枝
      if(!find_all_scores && val > alpha) { alpha= val; }
    }
    Board_isomorphic::restore(root_state, result);
    stats.on_search_end();
    result.best_move= best_move;
    result.best_score= best_value;
    // 搜尋完畢後，直接從 TT 中提取 PV 路徑
    result.best_path= get_best_path(root_state);
    return result;
  }
  // 從 TT 中極速提取 Principal Variation (PV) 路徑
  std::vector<int> get_best_path(Game_state state) {
    std::vector<int> path;
    std::vector<int> visited_moves; // 防止遇到循環狀態 (保險機制)
    // 限制最多提取的步數，避免遊戲狀態有 Bug 導致無窮迴圈
    int max_steps_to_extract= 40;
    for(int step= 0; step < max_steps_to_extract; ++step) {
      if(Game_logic::is_terminal(state)) break;
      auto moves= Game_logic::get_legal_moves(state);
      if(moves.empty()) break;
      int best_move= -1;
      int best_score= -INF;
      // 為了找這一步的最優解，我們不重新搜尋，而是只展開子節點，去查 TT
      for(int move: moves) {
        Game_state next_state= state;
        bool extra_turn= Game_logic::make_move(next_state, move);
        TT_out_v3 tt_res;
        int val= -INF;
        // 去 TT 裡面查這個子局面
        if(tt.lookup(next_state, tt_res)) {
          // 還原為 Negamax 分數視角
          int current_diff= next_state.scores[next_state.current_player] -
                            next_state.scores[!next_state.current_player];
          int abs_val= tt_res.value + current_diff;
          // 視角轉換
          val= extra_turn ? abs_val : -abs_val;
        } else {
          // 如果 TT 裡面沒有 (可能被擠掉了，或被剪枝沒搜到)
          // 實務上我們只能給個極低分跳過，或在這裡發起極淺層的搜尋
          val= -INF + 1;
        }
        if(val > best_score) {
          best_score= val;
          best_move= move;
        }
      }
      // 如果真的連一個有紀錄的步法都找不到，就提早結束提取
      if(best_move == -1) break;
      path.push_back(best_move);
      Game_logic::make_move(state, best_move);
    }
    return path;
  }
  // 輔助印出函式 (ASCII 棋盤視覺化版)
  static void print_search_result(const Search_result& result) {
    std::cout << "=== Search Result ===\n"
              << "Best Move   : " << result.best_move << "\n"
              << "Best Score  : " << result.best_score << "\n";
    // ----------------------------------------------------
    // ASCII 棋盤繪製區塊
    // ----------------------------------------------------
    auto center_pad= [](const std::string& s, int width) {
      int padding= width - static_cast<int>(s.length());
      if(padding <= 0) return s;
      int left= padding / 2;
      int right= padding - left;
      return std::string(left, ' ') + s + std::string(right, ' ');
    };
    auto left_pad= [](const std::string& s, int width) {
      int padding= width - static_cast<int>(s.length());
      if(padding <= 0) return s;
      return s + std::string(padding, ' ');
    };
    auto format_score= [](int score) {
      if(score <= -99999) return std::string("?"); // -INF 顯示為 --
      return std::to_string(score);
    };
    std::cout << "\nMove Scores Map:\n";
    // 1. 印出頂部的 Column 標號 (置中對齊每個 '+')
    //for(int c= 0; c <= BOARD_W; ++c) {
    //if(c > 0) std::cout << " ";
    //std::cout << center_pad(std::to_string(c), 7);
    //}
    //std::cout << "\n";
    // 2. 逐列印出棋盤
    for(int r= 0; r <= BOARD_H; ++r) {
      // 印出橫向邊 (Horizontal Edges)
      //std::string r_str= std::to_string(r);
      //if(r_str.length() < 2) r_str= " " + r_str; // 讓 Row 標號對齊 (佔 2 chars)
      //std::cout << r_str << " ";
      for(int c= 0; c < BOARD_W; ++c) {
        int h_idx= r * BOARD_W + c;
        std::cout << "+" << center_pad(format_score(result.all_move_scores[h_idx]), 7);
      }
      std::cout << "+\n"; // 最右側的頂點
      // 印出縱向邊 (Vertical Edges)，如果還沒到最後一列的話
      if(r < BOARD_H) {
        for(int c= 0; c <= BOARD_W; ++c) {
          int v_idx= NUM_H_EDGES + r * (BOARD_W + 1) + c;
          //if(c > 0) std::cout << " ";
          // 將縱向分數完美置中於 '+' 的正下方
          std::cout << left_pad(format_score(result.all_move_scores[v_idx]), 8);
        }
        std::cout << "\n";
      }
    }
    std::cout << "---------------------\n";
    if(!result.best_path.empty()) {
      std::cout << "Best Path   : ";
      for(size_t i= 0; i < result.best_path.size(); ++i) {
        std::cout << result.best_path[i];
        if(i + 1 < result.best_path.size()) { std::cout << " -> "; }
      }
      std::cout << "\n";
    }
    std::cout << "=====================\n";
  }
};
