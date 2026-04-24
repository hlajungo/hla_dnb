#pragma once
#include "game.hpp"
class Order_move {
public:
  /* deg3 > deg0 or deg1 > deg2
   */
  static void deg3012(const Game_state& state, std::vector<int>& moves) {
    std::vector<int> captures;  // deg = 3
    std::vector<int> safes;     // deg = 0 或 1
    std::vector<int> giveaways; // deg = 2
    captures.reserve(moves.size());
    safes.reserve(moves.size());
    giveaways.reserve(moves.size());
    for(int edge: moves) {
      // deg of neighbor box of edge
      int deg1= 0;
      int deg2= 0;
      if(edge < NUM_H_EDGES) { // 橫向
        int r= edge / BOARD_W;
        int c= edge % BOARD_W;
        if(r > 0) { deg1= state.box_degrees[(r - 1) * BOARD_W + c]; }
        if(r < BOARD_H) { deg2= state.box_degrees[r * BOARD_W + c]; }
      } else { // 縱向
        int v_idx= edge - NUM_H_EDGES;
        int r= v_idx / (BOARD_W + 1);
        int c= v_idx % (BOARD_W + 1);
        if(c > 0) { deg1= state.box_degrees[r * BOARD_W + (c - 1)]; }
        if(c < BOARD_W) { deg2= state.box_degrees[r * BOARD_W + c]; }
      }
      // 嚴格分類邏輯
      if(deg1 == 3 || deg2 == 3) {
        captures.push_back(edge);
      } else if(deg1 == 2 || deg2 == 2) {
        giveaways.push_back(edge);
      } else {
        safes.push_back(edge);
      }
    }
    moves.clear();
    // 順序：得分步 -> 安全步 -> 送分步 (盡量避免 deg = 2)
    moves.insert(moves.end(), captures.begin(), captures.end());
    moves.insert(moves.end(), safes.begin(), safes.end());
    moves.insert(moves.end(), giveaways.begin(), giveaways.end());
  }
  /* deg0 or deg1 > deg2 > deg3
   * Note: very bad.
   */
  void deg_0123(const Game_state& state, std::vector<int>& moves) {
    std::vector<int> safes;     // deg = 0 或 1
    std::vector<int> giveaways; // deg = 2
    std::vector<int> captures;  // deg = 3
    safes.reserve(moves.size());
    giveaways.reserve(moves.size());
    captures.reserve(moves.size());
    for(int edge: moves) {
      int deg1= 0;
      int deg2= 0;
      if(edge < NUM_H_EDGES) { // 橫向
        int r= edge / BOARD_W;
        int c= edge % BOARD_W;
        if(r > 0) { deg1= state.box_degrees[(r - 1) * BOARD_W + c]; }
        if(r < BOARD_H) { deg2= state.box_degrees[r * BOARD_W + c]; }
      } else { // 縱向
        int v_idx= edge - NUM_H_EDGES;
        int r= v_idx / (BOARD_W + 1);
        int c= v_idx % (BOARD_W + 1);
        if(c > 0) { deg1= state.box_degrees[r * BOARD_W + (c - 1)]; }
        if(c < BOARD_W) { deg2= state.box_degrees[r * BOARD_W + c]; }
      }
      // 嚴格分類邏輯
      if(deg1 == 3 || deg2 == 3) {
        captures.push_back(edge);
      } else if(deg1 == 2 || deg2 == 2) {
        giveaways.push_back(edge);
      } else {
        safes.push_back(edge);
      }
    }
    moves.clear();
    // 順序：安全步 -> 送分步 -> 得分步 (盡量避免 deg = 3)
    moves.insert(moves.end(), safes.begin(), safes.end());
    moves.insert(moves.end(), giveaways.begin(), giveaways.end());
    moves.insert(moves.end(), captures.begin(), captures.end());
  }
  /* deg3 > other
   */
  void deg3(const Game_state& state, std::vector<int>& moves) {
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
};
