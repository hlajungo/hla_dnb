#pragma once
#include "../game.hpp"
#include "../monitor_stat.hpp"
#include "../tt.hpp"
#include <algorithm>
#include <vector>
template<typename Tracker= Dummy_stats> class Negamax_tt {
private:
  Tracker stats;
  int max_depth;
  TT tt;
  // 啟發式評估：永遠返回 "當前 state.current_player" 的優勢分數
  int evaluate(const Game_state& state) {
    int p= state.current_player;
    int opp= !p;
    int diff= state.scores[p] - state.scores[opp];
    return diff;
  }
  void order_moves(const Game_state& state, std::vector<int>& moves) {
    // ... [保持你不變的 order_moves 邏輯] ...
    std::vector<std::pair<int, int>> scored_moves;
    scored_moves.reserve(moves.size());
    for(int edge: moves) {
      int priority= 0;
      bool will_score= false;
      if(edge < NUM_H_EDGES) { // 橫向
        int r= edge / BOARD_W;
        int c= edge % BOARD_W;
        if(r > 0) {
          if(state.box_degrees[(r - 1) * BOARD_W + c] == 3) will_score= true;
        }
        if(r < BOARD_H) {
          if(state.box_degrees[r * BOARD_W + c] == 3) will_score= true;
        }
      } else { // 縱向
        int v_idx= edge - NUM_H_EDGES;
        int r= v_idx / (BOARD_W + 1);
        int c= v_idx % (BOARD_W + 1);
        if(c > 0) {
          if(state.box_degrees[r * BOARD_W + (c - 1)] == 3) will_score= true;
        }
        if(c < BOARD_W) {
          if(state.box_degrees[r * BOARD_W + c] == 3) will_score= true;
        }
      }
      if(will_score) { priority= 10; }
      scored_moves.push_back({ priority, edge });
    }
    std::stable_sort(scored_moves.begin(), scored_moves.end(),
        [](const auto& a, const auto& b) { return a.first > b.first; });
    for(size_t i= 0; i < moves.size(); ++i) { moves[i]= scored_moves[i].second; }
  }
  // Negamax 核心遞迴
  int negamax(Game_state state, int depth, int alpha, int beta) {
    stats.on_node_visit(depth);
    // 1. 終止條件
    if(Game_logic::is_terminal(state)) { return evaluate(state); }
    if(depth <= 0) { return evaluate(state); }
    int alphaOrig= alpha;
    int current_p= state.current_player;
    int current_diff= state.scores[current_p] - state.scores[!current_p];
    // 2. TT 查表 (Lookup)
    TT_out tt_res;
    // 只接受更深的深度
    if(tt.lookup(state, tt_res) && tt_res.depth >= depth) {
      // 把以往的 Negamax 結果加上當前分數差
      int tt_absolute_value= tt_res.value + current_diff;
      if(tt_res.bound == Bound::EXACT) {
        return tt_absolute_value;
      } else if(tt_res.bound == Bound::LOWER) {
        alpha= std::max(alpha, tt_absolute_value);
      } else if(tt_res.bound == Bound::UPPER) {
        beta= std::min(beta, tt_absolute_value);
      }
      if(alpha >= beta) { return tt_absolute_value; }
    }
    // 3. 獲取並排序走法
    auto moves= Game_logic::get_legal_moves(state);
    order_moves(state, moves);
    if(!moves.empty()) { stats.on_interior_node(depth); }
    int best_value= -INF;
    int move_index= 0;
    // 4. 遍歷走法
    for(int move: moves) {
      move_index++;
      stats.on_move_evaluated(depth);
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
        stats.on_ab_cutoff(move_index, depth);
        break;
      }
    }
    // 5. 將結果寫入 TT (Store)
    // 儲存的是 Negamax 結果分數差，不是最終分數。
    TT_out new_tt;
    new_tt.value= best_value - current_diff;
    new_tt.depth= depth;
    if(best_value <= alphaOrig) {
      new_tt.bound= Bound::UPPER;
    } else if(best_value >= beta) {
      new_tt.bound= Bound::LOWER;
    } else {
      new_tt.bound= Bound::EXACT;
    }
    tt.insert(state, new_tt);
    return best_value;
  }
public:
  // [修改] 讓外部可以自訂 TT 的容量 (預設 100萬 個節點)
  Negamax_tt(int depth= 6, size_t tt_capacity= 1000000)
      : max_depth(depth), tt(tt_capacity) {}
  const Tracker& get_stats() const { return stats; }
  int get_best_move(const Game_state& root_state) {
    std::vector<int> moves= Game_logic::get_legal_moves(root_state);
    order_moves(root_state, moves);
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
    order_moves(root_state, moves);
    stats.on_search_start(max_depth, moves.size());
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
