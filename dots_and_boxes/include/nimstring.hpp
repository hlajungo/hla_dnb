#pragma once
#include "game.hpp"
// 假設上述代碼存在於 stuck_board.hpp 中
#include "stuckboard_v2.hpp"
#include <bitset>
#include <iostream>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set> // 【新增】用於去重與回合內記憶化
#include <vector>
class Nimstring {
public:
  /* * 1. 介面函數：評估整個殘局的全局 Nim 值
   * 傳入當前 Game_state 與你用 Stuck_board_v2 找出的所有 Components
   */
  static int evaluate_global_nim(
      const Game_state& st, const std::vector<Comp_boxes_v2>& all_components) {
    int global_nim= 0;
    std::cout << "\n--- Nimstring Evaluation Start ---\n";
    for(const auto& cb: all_components) {
      BOX_TYPE_V2 type= Stuck_board_v2::classify_chain(cb);
      // 隔離 Loony Games (長鏈或環不納入純粹的 XOR SG 值計算)
      if(type == BOX_TYPE_V2::LONG_CHAIN || type == BOX_TYPE_V2::LOOP) { continue; }
      std::cout << "[Tame Game] Evaluating: " << type << "\n";
      std::vector<int> comp_edges= get_component_edges(st, cb);
      auto local_nim= calculate_sg(st, comp_edges);
      std::cout << "  -> local_nim: " << local_nim << "\n";
      global_nim^= local_nim;
    }
    std::cout << ">>> FINAL Tame Nim-Value (All XOR): " << global_nim << " <<<\n";
    std::cout << "----------------------------------\n";
    return global_nim;
  }
  /*
   * 2. 輔助函數：將 Comp_boxes_v2 轉換為 edge 的集合
   */
  static std::vector<int> get_component_edges(
      const Game_state& st, const Comp_boxes_v2& cb) {
    std::set<int> edges_set;
    for(int box: cb.comp_boxes) {
      auto [t, b, l, r]= Game_logic::box2edge[box];
      if(!st.edges.test(t)) edges_set.insert(t);
      if(!st.edges.test(b)) edges_set.insert(b);
      if(!st.edges.test(l)) edges_set.insert(l);
      if(!st.edges.test(r)) edges_set.insert(r);
    }
    return std::vector<int>(edges_set.begin(), edges_set.end());
  }
  /*
   * 3. 核心函數：計算單一子圖 (Component) 的 Nim 值 (SG value)
   */
  static int calculate_sg(const Game_state& st, const std::vector<int>& comp_edges) {
    std::unordered_map<std::string, int> memo;
    return sg_recursive(st, comp_edges, memo);
  }
  static int evaluate_tame_board_monolithic(
      const Game_state& st, const std::vector<Comp_boxes_v2>& all_components) {
    std::cout << "\n--- Monolithic Tame Board Evaluation Start ---\n";
    std::set<int> unique_tame_edges;
    for(const auto& cb: all_components) {
      BOX_TYPE_V2 type= Stuck_board_v2::classify_chain(cb);
      if(type == BOX_TYPE_V2::LONG_CHAIN || type == BOX_TYPE_V2::LOOP) {
        std::cout << "[Loony Game] Ignored.\n";
        continue;
      }
      std::vector<int> comp_edges= get_component_edges(st, cb);
      for(int e: comp_edges) { unique_tame_edges.insert(e); }
    }
    std::vector<int> all_tame_edges(unique_tame_edges.begin(), unique_tame_edges.end());
    std::cout << ">>> Total Tame Edges to evaluate together: " << all_tame_edges.size()
              << "\n";
    if(all_tame_edges.empty()) {
      std::cout << ">>> FINAL Monolithic Nim-Value: 0 <<<\n";
      return 0;
    }
    int monolithic_nim= calculate_sg(st, all_tame_edges);
    std::cout << ">>> FINAL Monolithic Nim-Value: " << monolithic_nim << " <<<\n";
    std::cout << "----------------------------------------------\n";
    return monolithic_nim;
  }
private:
  static int sg_recursive(const Game_state& st, const std::vector<int>& comp_edges,
      std::unordered_map<std::string, int>& memo) {
    std::string mask_str= "";
    bool all_played= true;
    for(int e: comp_edges) {
      if(!st.edges.test(e)) {
        mask_str+= "0";
        all_played= false;
      } else {
        mask_str+= "1";
      }
    }
    if(all_played) return 0;
    if(memo.count(mask_str)) return memo[mask_str];
    std::vector<Game_state> end_turn_states;
    std::unordered_set<std::string>
        turn_visited; // 【修復】：傳入 visited set 防止連吃展開爆炸
    find_end_turn_states(st, comp_edges, end_turn_states, turn_visited);
    std::bitset<256> mex_set;
    std::unordered_set<std::string> unique_ends; // 【修復】：去重對手狀態，避免多餘展開
    for(const auto& next_st: end_turn_states) {
      // 產生 next_st 的 mask 用於去重
      std::string next_mask= "";
      for(int e: comp_edges) next_mask+= next_st.edges.test(e) ? "1" : "0";
      if(unique_ends.count(next_mask)) continue; // 已經評估過這個結局盤面
      unique_ends.insert(next_mask);
      mex_set.set(sg_recursive(next_st, comp_edges, memo));
    }
    int mex= 0;
    while(mex_set.test(mex)) mex++;
    memo[mask_str]= mex;
    return mex;
  }
  /*
   * 處理「連吃 (Turn Compression)」的狀態搜尋
   * 【修復】：增加 visited 參數，阻擋 O(N!) 的同回合內重複路徑搜索
   */
  static void find_end_turn_states(Game_state curr, const std::vector<int>& comp_edges,
      std::vector<Game_state>& results, std::unordered_set<std::string>& visited) {
    // 建立當前盤面的 mask 以記錄走訪
    std::string mask= "";
    for(int e: comp_edges) mask+= curr.edges.test(e) ? "1" : "0";
    if(visited.count(mask)) return; // 該回合內已經從別的連吃順序到達過此盤面
    visited.insert(mask);
    for(int e: comp_edges) {
      if(!curr.edges.test(e)) {
        Game_state next_st= curr;
        bool gained_box= Game_logic::make_move(next_st, e);
        if(gained_box) {
          // 得分了，繼續遞迴搜尋
          find_end_turn_states(next_st, comp_edges, results, visited);
        } else {
          // 沒得分，回合結束，加入交給對手的集合
          results.push_back(next_st);
        }
      }
    }
  }
};
