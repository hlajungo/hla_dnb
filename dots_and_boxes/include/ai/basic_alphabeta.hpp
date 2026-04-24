#pragma once
#include "game.hpp"
#include <algorithm>
#include <limits>
#include <vector>
class Basic_alphabeta {
private:
  bool ai_player_id; // 改為 bool，對應 Game_state 的定義 (0: P1, 1: P2)
  int max_depth;
  // 評估函數
  int evaluate(const Game_state& state) {
    // ai_player_id 是 bool，直接轉型為 int (0 或 1) 作為陣列索引
    int ai_idx= ai_player_id;
    int opp_idx= !ai_player_id;
    int score_diff= state.scores[ai_idx] - state.scores[opp_idx];
    // 終局檢測：給予極大權重
    if(Game_logic::is_terminal(state)) {
      if(state.scores[ai_idx] > state.scores[opp_idx]) {
        return 10000 + score_diff;
      } else if(state.scores[ai_idx] < state.scores[opp_idx]) {
        return -10000 + score_diff;
      }
    }
    return score_diff;
  }
  // 走法排序 (Heuristic Move Ordering)
  void order_moves(const Game_state& state, std::vector<int>& moves) {
    // 策略：
    // 1. 能得分的步 (相鄰格子的 degree == 3) -> 優先級最高
    // 2. 安全的步 (相鄰格子的 degree < 1) -> 優先級次之 (degree 0 -> 變1, 安全)
    // 3. 危險的步 (相鄰格子的 degree == 2) -> 優先級最低 (下了變3, 送分)
    // 為了效能，我們這裡只實作 "優先得分"。
    // 由於我們有 box_degrees 陣列，這可以 O(1) 檢查，不需要模擬 make_move。
    std::vector<std::pair<int, int>> scored_moves;
    scored_moves.reserve(moves.size());
    for(int edge: moves) {
      int priority= 0;
      // 檢查該邊影響的格子
      bool will_score= false;
      if(edge < NUM_H_EDGES) { // 橫向
        int r= edge / BOARD_W;
        int c= edge % BOARD_W;
        if(r > 0) { // 上格
          int top_box= (r - 1) * BOARD_W + c;
          if(state.box_degrees[top_box] == 3) will_score= true;
        }
        if(r < BOARD_H) { // 下格
          int bot_box= r * BOARD_W + c;
          if(state.box_degrees[bot_box] == 3) will_score= true;
        }
      } else { // 縱向
        int v_idx= edge - NUM_H_EDGES;
        int r= v_idx / (BOARD_W + 1);
        int c= v_idx % (BOARD_W + 1);
        if(c > 0) { // 左格
          int left_box= r * BOARD_W + (c - 1);
          if(state.box_degrees[left_box] == 3) will_score= true;
        }
        if(c < BOARD_W) { // 右格
          int right_box= r * BOARD_W + c;
          if(state.box_degrees[right_box] == 3) will_score= true;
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
  // Alpha-Beta 遞迴函數
  int alphabeta(Game_state state, int depth, int alpha, int beta, bool is_maximizing) {
    if(depth == 0 || Game_logic::is_terminal(state)) { return evaluate(state); }
    std::vector<int> moves= Game_logic::get_legal_moves(state);
    order_moves(state, moves);
    if(is_maximizing) {
      int max_eval= std::numeric_limits<int>::min();
      for(int move: moves) {
        Game_state next_state= state; // Fast copy
        bool extra_turn= Game_logic::make_move(next_state, move);
        int eval;
        if(extra_turn) {
          // 得分回合，不減深度，繼續 Max 層
          eval= alphabeta(next_state, depth, alpha, beta, true);
        } else {
          // 換人，減深度，進入 Min 層
          eval= alphabeta(next_state, depth - 1, alpha, beta, false);
        }
        max_eval= std::max(max_eval, eval);
        alpha= std::max(alpha, eval);
        if(beta <= alpha) {
          break; // Beta Cut-off
        }
      }
      return max_eval;
    } else {
      // Minimizing Player (對手)
      int min_eval= std::numeric_limits<int>::max();
      for(int move: moves) {
        Game_state next_state= state;
        bool extra_turn= Game_logic::make_move(next_state, move);
        int eval;
        if(extra_turn) {
          // 對手得分，不減深度，繼續 Min 層
          eval= alphabeta(next_state, depth, alpha, beta, false);
        } else {
          // 換回 AI，減深度，進入 Max 層
          eval= alphabeta(next_state, depth - 1, alpha, beta, true);
        }
        min_eval= std::min(min_eval, eval);
        beta= std::min(beta, eval);
        if(beta <= alpha) {
          break; // Alpha Cut-off
        }
      }
      return min_eval;
    }
  }
public:
  Basic_alphabeta(int depth= 4): max_depth(depth) {}
  int get_best_move(const Game_state& root_state) {
    ai_player_id= root_state.current_player; // 自動鎖定當前玩家為 AI
    std::vector<int> moves= Game_logic::get_legal_moves(root_state);
    order_moves(root_state, moves);
    int best_move= -1;
    int best_value= std::numeric_limits<int>::min();
    // 初始 Alpha/Beta
    int alpha= std::numeric_limits<int>::min();
    int beta= std::numeric_limits<int>::max();
    for(int move: moves) {
      Game_state next_state= root_state;
      bool extra_turn= Game_logic::make_move(next_state, move);
      int value;
      if(extra_turn) {
        value= alphabeta(next_state, max_depth, alpha, beta, true);
      } else {
        value= alphabeta(next_state, max_depth - 1, alpha, beta, false);
      }
      if(value > best_value) {
        best_value= value;
        best_move= move;
      }
      alpha= std::max(alpha, value);
    }
    return best_move;
  }
  std::vector<int> get_all_move_values(const Game_state&) { return {}; }
};
