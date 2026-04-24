#pragma once
#include "game.hpp"
#include <queue>
using Graph= std::unordered_map<int, std::vector<int>>;
struct Comp_boxes {
  bool has_boundary_edge;
  std::vector<int> comp_boxes;
};
/*
 */
enum class BOX_TYPE { NONE= 0, SHORT_CHAIN, LONG_CHAIN, LOOP };
/*
 */
struct Stuck_board_stats {
  std::vector<BOX_TYPE> box_type{ NUM_BOXES, BOX_TYPE::NONE };
  int short_chain_1box= 0;
  int short_chain_2box= 0;
  int long_chain= 0;
  int loop= 0;
  int total_long_and_loop_boxes= 0; // 用於修正分數計算 (見下方邏輯檢查)
  // 輔助函數：算總短鏈數
  int total_short_chains() const { return short_chain_1box + short_chain_2box; }
  //Stuck_board_stats() { box_type= std::vector<int>(NUM_BOXES, BOX_TYPE::NONE); }
};
/* For Stuck Board method.
 */
class Stuck_board {
public:
  static bool is_stuck_board(const Game_state& st) {
    for(auto deg: st.box_degrees) {
      // deg == 4 是完成的 box
      if(deg != 2 && deg != 4) { return false; }
    }
    return true;
  }
  static Graph get_graph(const Game_state& st, const std::vector<int>& moves) {
    auto get_empty_edges_from_box= [&](int box) {
      auto [t, b, l, r]= Game_logic::box2edge[box];
      std::vector<int> e;
      if(!st.edges[t]) e.push_back(t);
      if(!st.edges[b]) e.push_back(b);
      if(!st.edges[l]) e.push_back(l);
      if(!st.edges[r]) e.push_back(r);
      return e;
    };
    Graph E(moves.size());
    // Turn moves into sorted unique boxes
    std::vector<int> boxes;
    for(auto move: moves) {
      auto [b1, b2]= Game_logic::edge_to_box(move);
      if(b1 != -1) { boxes.push_back(b1); }
      if(b2 != -1) { boxes.push_back(b2); }
    }
    std::sort(boxes.begin(), boxes.end());
    auto last= std::unique(boxes.begin(), boxes.end());
    boxes.erase(last, boxes.end());
    // Make graph by boxes
    for(const auto b: boxes) {
      auto es= get_empty_edges_from_box(b);
      for(int e1: es) {
        for(int e2: es) {
          if(e1 != e2) { E[e1].push_back(e2); }
        }
      }
    }
    return E;
  }
  inline static bool is_boundary_edge(int edge) {
    if(edge < NUM_H_EDGES) {
      // 處理橫向邊 (Horizontal Edges)
      // 最上方的橫邊：索引落在 0 到 BOARD_W - 1
      if(edge < BOARD_W) { return true; }
      // 最下方的橫邊：索引落在最後一排
      // 也就是大於等於 BOARD_H * BOARD_W
      if(edge >= BOARD_H * BOARD_W) { return true; }
    } else {
      // 處理縱向邊 (Vertical Edges)
      // 先將索引平移，變成從 0 開始的縱向邊索引
      int v_edge= edge - NUM_H_EDGES;
      // 計算這條縱向邊位於該列的第幾個位置
      int col= v_edge % (BOARD_W + 1);
      // 最左側的縱邊 (col == 0) 或 最右側的縱邊 (col == BOARD_W)
      if(col == 0 || col == BOARD_W) { return true; }
    }
    return false;
  }
  /*
   * @return Neighbor boxes
   */
  static std::vector<Comp_boxes> graph_to_comp_boxes(const Graph& g) {
    std::vector<Comp_boxes> result;
    std::vector<bool> visited(NUM_EDGES, false); // 記錄已經走訪過的邊 (節點)
    for(const auto& [node, neighbors]: g) {
      if(visited[node]) { continue; }
      visited[node]= true;
      std::queue<int> q;
      Comp_boxes cb{ false, {} };
      q.push(node);
      while(!q.empty()) {
        int curr_edge= q.front();
        q.pop();
        auto it= g.find(curr_edge);
        if(it != g.end()) {
          for(int neighbor: it->second) {
            if(!visited[neighbor]) {
              visited[neighbor]= true;
              q.push(neighbor);
            }
          }
        }
        //
        if(is_boundary_edge(curr_edge)) { cb.has_boundary_edge= true; }
        auto [b1, b2]= Game_logic::edge_to_box(curr_edge);
        if(b1 != -1) cb.comp_boxes.push_back(b1);
        if(b2 != -1) cb.comp_boxes.push_back(b2);
      }
      if(!cb.comp_boxes.empty()) {
        // 先排序，再利用 std::unique 將重複元素移到尾部，最後 erase 刪除
        std::sort(cb.comp_boxes.begin(), cb.comp_boxes.end());
        cb.comp_boxes.erase(
            std::unique(cb.comp_boxes.begin(), cb.comp_boxes.end()), cb.comp_boxes.end());
        result.push_back(std::move(cb));
      }
    }
    return result;
  }
  inline static bool is_long_chain(const Comp_boxes& cb) {
    if(cb.has_boundary_edge == false) { return false; }
    if(cb.comp_boxes.size() >= 3) { return true; }
    return false;
  }
  inline static bool is_short_chain(const Comp_boxes& cb) {
    if(cb.has_boundary_edge == false) { return false; }
    if(cb.comp_boxes.size() < 3) { return true; }
    return false;
  }
  inline static bool is_loop(const Comp_boxes& cb) {
    if(cb.has_boundary_edge == false) { return true; }
    return false;
  }
  /*
   */
  static Stuck_board_stats get_stuck_board_stats(
      const Game_state& state, const std::vector<int>& moves) {
    // 1. Game_state -> Graph -> vector of Comp_boxes
    auto graph= Stuck_board::get_graph(state, moves);
    std::vector<Comp_boxes> v_cb= Stuck_board::graph_to_comp_boxes(graph);
    //for(auto cb: v_cb) {
    //for(auto v: cb.comp_boxes) { std::cout << v << " "; }
    //std::cout << "\n";
    //}
    // 2. Make stats
    Stuck_board_stats stats;
    for(auto& cb: v_cb) {
      if(Stuck_board::is_long_chain(cb)) {
        for(auto b: cb.comp_boxes) { stats.box_type[b]= BOX_TYPE::LONG_CHAIN; }
        stats.long_chain++;
        stats.total_long_and_loop_boxes+= cb.comp_boxes.size();
      } else if(Stuck_board::is_short_chain(cb)) {
        if(cb.comp_boxes.size() == 1) {
          stats.box_type[cb.comp_boxes[0]]= BOX_TYPE::SHORT_CHAIN;
          stats.short_chain_1box++;
        } else if(cb.comp_boxes.size() == 2) {
          stats.box_type[cb.comp_boxes[0]]= BOX_TYPE::SHORT_CHAIN;
          stats.box_type[cb.comp_boxes[1]]= BOX_TYPE::SHORT_CHAIN;
          stats.short_chain_2box++;
        }
      } else if(Stuck_board::is_loop(cb)) {
        for(auto b: cb.comp_boxes) { stats.box_type[b]= BOX_TYPE::LOOP; }
        stats.loop++;
        stats.total_long_and_loop_boxes+= cb.comp_boxes.size();
      } else {
        // Should not happen
        std::cout << "Stuck Board bad\n";
      }
    }
    return stats;
  }
  static int get_score_from_stats(
      const Game_state& state, const Stuck_board_stats& stats) {
    // 1. Short chain, score from current player view
    int short_chain_score= 0;
    bool odd_1box= stats.short_chain_1box % 2;
    bool odd_2box= stats.short_chain_2box % 2;
    // P2 吃 1, P1 吃 2
    if(odd_1box && odd_2box) short_chain_score= 1;
    // P2 吃 1
    else if(odd_1box && !odd_2box)
      short_chain_score= -1;
    // P1 吃 2
    else if(!odd_1box && odd_2box)
      short_chain_score= -2;
    else
      short_chain_score= 0;
    // 2. Loop and Long chain, score from controller view
    int sacrifice= stats.loop * 4 + stats.long_chain * 2;
    if(stats.loop + stats.long_chain > 0) {
      if(stats.long_chain > 0)
        sacrifice-= 2;
      else
        sacrifice-= 4;
    }
    int long_and_loop_score_diff= stats.total_long_and_loop_boxes - 2 * sacrifice;
    // Second player is controller, changine score view from controller to current player.
    if(get_controller(state, stats) != state.current_player) {
      long_and_loop_score_diff*= -1;
    }
    // 3. current score diff, score view from current player.
    int current_captured_diff=
        state.scores[state.current_player] - state.scores[!state.current_player];
    //Game_logic::print_board(state);
    //std::cout << current_captured_diff << " " << short_chain_score << " "
    //<< long_and_loop_score_diff << "\n";
    return current_captured_diff + short_chain_score + long_and_loop_score_diff;
  }
  static int evaluate_stuck_board(
      const Game_state& state, const std::vector<int>& moves) {
    // 1. 建圖 + BFS + 統計
    Stuck_board_stats stats= get_stuck_board_stats(state, moves);
    // 2. 計算 controller 分數
    int score_diff= get_score_from_stats(state, stats);
    // 2. 判斷控制權
    bool controller= get_controller(state, stats);
    if(controller != state.current_player) {
      // 對手必勝
      if(score_diff < 0) {
        return score_diff;
      } else {
        return -INF;
      }
    } else {
      // 我方必勝
      if(score_diff > 0) {
        return score_diff;
      } else {
        return -INF;
      }
    }
  }
  static void print_stats(const Stuck_board_stats& stats) {
    std::cout << "=== Stuck Board Stats ===\n"
              << "Short Chains (1 Box)  : " << stats.short_chain_1box << "\n"
              << "Short Chains (2 Box)  : " << stats.short_chain_2box << "\n"
              << "Total Short Chains    : " << stats.total_short_chains() << "\n"
              << "-------------------------\n"
              << "Long Chains           : " << stats.long_chain << "\n"
              << "Loops                 : " << stats.loop << "\n"
              << "Long/Loop Total Boxes : " << stats.total_long_and_loop_boxes << "\n"
              << "=========================\n";
  }
  static bool get_controller(const Game_state& state, const Stuck_board_stats& stats) {
    // 若奇數個 short chain, 則先手(當前玩家)為控制者
    bool controller= (stats.total_short_chains() % 2 == 1) ? state.current_player
                                                           : !state.current_player;
    return controller;
  }
private:
};
