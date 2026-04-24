#pragma once
#include "../game.hpp"
#include "../monitor_stat.hpp"
#include "../stuckboard.hpp"
#include "../tt_v2.hpp"
#include <algorithm>
#include <vector>
template<typename Tracker= Dummy_stats> class Negamax_tt_v2_stuckboard {
private:
  Tracker stats;
  int max_depth;
  TT_v2<Tracker> tt;
  // 啟發式評估：返回絕對 score_diff
  int evaluate(const Game_state& state) {
    return state.scores[state.current_player] - state.scores[!state.current_player];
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
  /* Very Bad, need more checking.
     */
  void order_moves2(const Game_state& state, std::vector<int>& moves) {
    // 建立一個紀錄每條邊優先級的陣列，預設為極小值
    std::vector<int> edge_scores(NUM_EDGES, -INF);
    auto g= Stuck_board::get_graph(state, moves);
    auto v_cb= Stuck_board::graph_to_comp_boxes(g);
    for(auto& cb: v_cb) {
      bool is_stuck_board= true;
      // 1. 已經成型的死局 (Chain 或 Loop)
      for(auto box: cb.comp_boxes) {
        if(state.box_degrees[box] != 2) {
          is_stuck_board= false;
          break;
        }
      }
      if(is_stuck_board) {
        for(auto box: cb.comp_boxes) {
          auto [t, b, l, r]= Game_logic::box2edge[box];
          // 這些是「送分邊」，先手走必定糟糕。
          // 我們給予極低分 (-1000) 讓它們墊底，而不是直接剔除，保證引擎安全性。
          //if(!state.edges[t]) edge_scores[t]= std::max(edge_scores[t], -1000);
          //if(!state.edges[b]) edge_scores[b]= std::max(edge_scores[b], -1000);
          //if(!state.edges[l]) edge_scores[l]= std::max(edge_scores[l], -1000);
          //if(!state.edges[r]) edge_scores[r]= std::max(edge_scores[r], -1000);
          if(!state.edges[t]) edge_scores[t]= -1000;
          if(!state.edges[b]) edge_scores[b]= -1000;
          if(!state.edges[l]) edge_scores[l]= -1000;
          if(!state.edges[r]) edge_scores[r]= -1000;
        }
      }
      // 2. 此 cb 還有操作空間，需要正常搜索
      else {
        for(auto box: cb.comp_boxes) {
          // 注意：deg 代表「已畫上的邊數」
          auto deg= state.box_degrees[box];
          int score= 0;
          if(deg == 3) {
            score= 1000; // 優先 1 (差 1 空邊)：可以直接得分
          } else if(deg == 1 || deg == 0) {
            score= 500; // 次要 (差 4 或 3 空邊)：安全步，不會立刻送分
          } else if(deg == 2) {
            // 最末 (差 2 空邊)：危險步，會送分。但因為不在成型死局中，優先度大於 -1000
            score= 100;
          }
          auto [t, b, l, r]= Game_logic::box2edge[box];
          // 使用 std::max 處理相鄰 Box 分數衝突的問題 (取最高利益)
          if(!state.edges[t]) edge_scores[t]= std::max(edge_scores[t], score);
          if(!state.edges[b]) edge_scores[b]= std::max(edge_scores[b], score);
          if(!state.edges[l]) edge_scores[l]= std::max(edge_scores[l], score);
          if(!state.edges[r]) edge_scores[r]= std::max(edge_scores[r], score);
        }
      }
    }
    // 3. 把計算好的分數綁定到 moves 上
    std::vector<std::pair<int, int>> scored_moves;
    scored_moves.reserve(moves.size());
    for(int edge: moves) {
      // 萬一有邊沒被算到 (理論上不可能)，給個預設分 0
      int s= (edge_scores[edge] != -INF) ? edge_scores[edge] : 0;
      scored_moves.push_back({ s, edge });
    }
    // 4. 穩定排序 (分數高的在前面)
    std::stable_sort(scored_moves.begin(), scored_moves.end(),
        [](const auto& a, const auto& b) { return a.first > b.first; });
    // 5. 寫回 moves
    for(size_t i= 0; i < moves.size(); ++i) { moves[i]= scored_moves[i].second; }
  }
  /* * Negamax 核心遞迴 (附帶 TT, Score Decoupling, 及 Stuck Board 提早剪枝)
   */
  int negamax(Game_state state, int depth, int alpha, int beta) {
    //Game_logic::print_board(state);
    stats.on_node_visit(depth);
    // ------------------------------------------------------------------------
    // 1. 基礎終止條件檢查
    // ------------------------------------------------------------------------
    if(Game_logic::is_terminal(state)) {
      stats.on_leaf_node();
      return evaluate(state);
    }
    if(depth <= 0) {
      stats.on_leaf_node();
      return evaluate(state);
    }
    int alphaOrig= alpha;
    int current_p= state.current_player;
    // 計算歷史分數包袱 (Score Decoupling 的核心，用來將絕對分數轉為未來淨利潤)
    int current_diff= state.scores[current_p] - state.scores[!current_p];
    // ------------------------------------------------------------------------
    // 2. Transposition Table (TT) 查表
    // ------------------------------------------------------------------------
    TT_out_v2 tt_res;
    if(tt.lookup(state, tt_res) && tt_res.depth >= depth) {
      // 完美還原：TT 儲存的是「未來淨分數」，加上「當前歷史分數包袱」即為當前路徑絕對分數
      int tt_absolute_value= tt_res.value + current_diff;
      if(tt_res.bound == Bound_v2::EXACT) {
        stats.on_leaf_node();
        return tt_absolute_value;
      } else if(tt_res.bound == Bound_v2::LOWER) {
        alpha= std::max(alpha, tt_absolute_value);
      } else if(tt_res.bound == Bound_v2::UPPER) {
        beta= std::min(beta, tt_absolute_value);
      }
      if(alpha >= beta) {
        stats.on_leaf_node();
        return tt_absolute_value;
      }
    }
    // ------------------------------------------------------------------------
    // 3. 獲取走法與進階盤面評估 (Stuck Board)
    // ------------------------------------------------------------------------
    auto moves= Game_logic::get_legal_moves(state);
    stats.on_stuck_board_check(); // 紀錄進行了一次 Stuck Board 評估嘗試
    if(Stuck_board::is_stuck_board(state)) {
      stats.on_stuck_board_detected(); // 確定進入 Stuck Board 狀態
      auto score_diff= Stuck_board::evaluate_stuck_board(state, moves);
      //std::cout << "sb : " << score_diff << "\n";
      if(score_diff != -INF) {
        stats.on_stuck_board_pruned(moves.size());
        stats.on_leaf_node();
        TT_out_v2 tt_out;
        tt_out.value= score_diff - current_diff; // 解耦合寫入
        tt_out.depth= 1000;                      // 給予極大深度保證查表命中
        tt_out.bound= Bound_v2::EXACT;
        tt.insert(state, tt_out);
        return score_diff;
      }
      // If score_diff == INF, then controller can't win, need search.
    }
    // ------------------------------------------------------------------------
    // 4. 走法排序與遞迴展開
    // ------------------------------------------------------------------------
    order_moves(state, moves);
    if(!moves.empty()) { stats.on_interior_node(depth); }
    int best_value= -INF;
    int move_index= 0;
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
    // ------------------------------------------------------------------------
    // 5. 將搜索結果寫入 TT (Store)
    // ------------------------------------------------------------------------
    TT_out_v2 new_tt;
    new_tt.value= best_value - current_diff; // 徹底解耦合：只存未來淨利潤
    new_tt.depth= depth;
    if(best_value <= alphaOrig) {
      new_tt.bound= Bound_v2::UPPER; // All-Node (Fail-Low)
    } else if(best_value >= beta) {
      new_tt.bound= Bound_v2::LOWER; // Cut-Node (Fail-High)
    } else {
      new_tt.bound= Bound_v2::EXACT; // PV-Node
    }
    tt.insert(state, new_tt);
    return best_value;
  }
public:
  Negamax_tt_v2_stuckboard(int depth= 6, size_t tt_capacity= 1000000)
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
