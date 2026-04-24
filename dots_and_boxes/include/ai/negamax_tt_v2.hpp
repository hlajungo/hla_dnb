#pragma once
#include "../game.hpp"
#include "../monitor_stat.hpp"
#include "../tt_v2.hpp"
#include <algorithm>
#include <vector>
template<typename Tracker= Dummy_stats> class Negamax_tt_v2 {
private:
  Tracker stats;
  int max_depth;
  TT_v2<Tracker> tt;
  // 啟發式評估：永遠返回 "當前 state.current_player" 的絕對優勢分數
  int evaluate(const Game_state& state) {
    int p= state.current_player;
    int opp= !p;
    return state.scores[p] - state.scores[opp];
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
    stats.on_node_visit(depth);
    // 1. 終止條件
    if(Game_logic::is_terminal(state)) { return evaluate(state); }
    if(depth <= 0) { return evaluate(state); }
    int alphaOrig= alpha;
    int current_p= state.current_player;
    // 計算歷史分數包袱 (Score Decoupling 的核心)
    int current_diff= state.scores[current_p] - state.scores[!current_p];
    // 2. TT 查表 (Lookup)
    TT_out_v2 tt_res;
    if(tt.lookup(state, tt_res) && tt_res.depth >= depth) {
      // 完美還原：TT 儲存的是「未來淨分數」，加上「當前歷史分數包袱」即為當前路徑絕對分數
      int tt_absolute_value= tt_res.value + current_diff;
      if(tt_res.bound == Bound_v2::EXACT) {
        return tt_absolute_value;
      } else if(tt_res.bound == Bound_v2::LOWER) {
        alpha= std::max(alpha, tt_absolute_value);
      } else if(tt_res.bound == Bound_v2::UPPER) {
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
        // Extra turn: 繼續當前玩家的回合，深度不減 (Chain-following 技巧)
        val= negamax(next_state, depth, alpha, beta);
      } else {
        // 交替回合: 換對手，視角翻轉，深度減 1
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
    TT_out_v2 new_tt;
    // 徹底解耦合：只存「未來淨利潤 (Net Future Score)」
    new_tt.value= best_value - current_diff;
    new_tt.depth= depth;
    // All-Node / Fail-Low / UPPERBOUND
    // 全搜過，比原本的保底分數 alpha 還糟糕，最高的分
    if(best_value <= alphaOrig) {
      new_tt.bound= Bound_v2::UPPER;
    }
    // Cut-Node / Fail-High / LOWERBOUND
    // 對手剪枝，至少有的分數
    else if(best_value >= beta) {
      new_tt.bound= Bound_v2::LOWER;
    } else {
      new_tt.bound= Bound_v2::EXACT;
    }
    tt.insert(state, new_tt);
    return best_value;
  }
public:
  Negamax_tt_v2(int depth= 6, size_t tt_capacity= 1000000)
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
};
