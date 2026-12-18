#pragma once
#include "Fixed_vector.hpp"
#include "Game_state.hpp"
#include <algorithm>
using namespace game_logic;
// 定義一個上下文結構，用來在 Negamax 頂層一次性算好，避免重複呼叫 D8 轉換
struct Subboard_context {
  edge_t orig_comp;  // 原始遮罩 (0是空邊，1是外界/邊界)
  edge_t clean_comp; // 取反並去除多餘 1 的 orig_comp
  edge_t canonical;  // 老大遮罩 (平移對齊後的淨化遮罩)
};
namespace subboard {
inline Fixed_vector<edge_t, MAX_SUBBOARD> get_comps(const Game_state& state) {
  Fixed_vector<edge_t, MAX_SUBBOARD> result;
  // 取得所有合法的未下邊界
  edge_t unvisited_moves= game_logic::get_legal_moves(state);
  edge_t visited_edges= 0;
  while(unvisited_moves) {
    int start_edge= game_logic::pop_lsb(unvisited_moves);
    // 若該邊已被之前的連通區塊包含，則跳過
    if(game_logic::test_bit(visited_edges, start_edge)) { continue; }
    edge_t frontier= 0;
    edge_t comp_edges= 0; // 記錄當前連通區塊內的邊
    game_logic::set_bit(frontier, start_edge);
    game_logic::set_bit(visited_edges, start_edge);
    // 位元板擴展，取代傳統 Queue
    while(frontier) {
      int curr= game_logic::pop_lsb(frontier);
      game_logic::set_bit(comp_edges, curr);
      auto [b1, b2]= game_logic::edge_to_box(curr);
      // 定義展開相鄰格子空邊的邏輯
      auto process_box= [&](int b) {
        if(b != -1) {
          // 取得該格子內的所有空邊
          edge_t empty_in_box= (~state.edges) & game_logic::box_masks[b];
          // 篩選出尚未被拜訪過的空邊
          edge_t new_edges= empty_in_box & ~visited_edges;
          if(new_edges) {
            frontier|= new_edges;
            visited_edges|= new_edges; // 提早標記拜訪，避免重複推入 frontier
          }
        }
      };
      process_box(b1);
      process_box(b2);
    }
    // 將連通區塊的邊反轉，滿足非 comps 的邊填 1 的需求
    result.push_back(~comp_edges);
  }
  return result;
}
// ==========================================
// 1. 基礎翻轉操作 (幾何同構轉換)
// ==========================================
// 水平翻轉
inline edge_t flip_h(edge_t comp) {
  edge_t unvisited= (~comp) & VALID_EDGES_MASK;
  edge_t result= VALID_EDGES_MASK;
  while(unvisited) {
    int idx= pop_lsb(unvisited);
    Move m= edge_to_move(idx);
    int new_r= m.r;
    int new_c= m.is_vertical ? (BOARD_W - m.c) : (BOARD_W - 1 - m.c);
    clear_bit(result, move_to_edge(new_r, new_c, m.is_vertical));
  }
  return result;
}
// 垂直翻轉
inline edge_t flip_v(edge_t comp) {
  edge_t unvisited= (~comp) & VALID_EDGES_MASK;
  edge_t result= VALID_EDGES_MASK;
  while(unvisited) {
    int idx= pop_lsb(unvisited);
    Move m= edge_to_move(idx);
    int new_r= m.is_vertical ? (BOARD_H - 1 - m.r) : (BOARD_H - m.r);
    int new_c= m.c;
    clear_bit(result, move_to_edge(new_r, new_c, m.is_vertical));
  }
  return result;
}
#if BOARD_W == BOARD_H
// 對角翻轉 (主對角線，僅限正方形棋盤)
inline edge_t flip_d(edge_t comp) {
  edge_t unvisited= (~comp) & VALID_EDGES_MASK;
  edge_t result= VALID_EDGES_MASK;
  while(unvisited) {
    int idx= pop_lsb(unvisited);
    Move m= edge_to_move(idx);
    // 對角翻轉：r 和 c 互換，且 is_vertical 反轉
    clear_bit(result, move_to_edge(m.c, m.r, !m.is_vertical));
  }
  return result;
}
#endif
// ==========================================
// 2. 升級版：具備「邊界鎖定」的平移函數
// ==========================================
inline edge_t normalize_component(edge_t comp) {
  int min_r_hor= 1000000, min_c_hor= 1000000;
  int min_r_ver= 1000000, min_c_ver= 1000000;
  bool touch_bottom= false, touch_right= false;
  edge_t unvisited= (~comp) & VALID_EDGES_MASK;
  if(!unvisited) return comp;
  // 第一階段：尋找邊界極值，並偵測是否接觸右/下邊界
  edge_t temp= unvisited;
  while(temp) {
    int idx= pop_lsb(temp);
    Move m= edge_to_move(idx);
    if(!m.is_vertical) {
      min_r_hor= std::min(min_r_hor, m.r);
      min_c_hor= std::min(min_c_hor, m.c);
      if(m.r == BOARD_H) touch_bottom= true; // 碰到最底部的橫線
    } else {
      min_r_ver= std::min(min_r_ver, m.r);
      min_c_ver= std::min(min_c_ver, m.c);
      if(m.c == BOARD_W) touch_right= true; // 碰到最右側的直線
    }
  }
  // 第二階段：計算位移量 (若接觸到右/下邊界，則該軸禁止偏移，防止脫離邊界)
  int delta_r= 0;
  if(min_r_hor > 0 && !touch_bottom) { delta_r= std::min(min_r_hor - 1, min_r_ver); }
  int delta_c= 0;
  if(min_c_ver > 0 && !touch_right) { delta_c= std::min(min_c_ver - 1, min_c_hor); }
  // 第三階段：重建棋局
  edge_t result= VALID_EDGES_MASK;
  temp= unvisited;
  while(temp) {
    int idx= pop_lsb(temp);
    Move m= edge_to_move(idx);
    clear_bit(result, move_to_edge(m.r - delta_r, m.c - delta_c, m.is_vertical));
  }
  return result;
}
// ==========================================
// 3. 核心 API：取得標準化 (老大) 的子棋局
// ==========================================
inline edge_t get_canonical_component(edge_t comp) {
  // 收集所有可能的同構變換
  edge_t variants[8];
  int count= 0;
  variants[count++]= comp;
  variants[count++]= flip_h(comp);
  variants[count++]= flip_v(comp);
  variants[count++]= flip_h(flip_v(comp)); // 旋轉 180 度
#if BOARD_W == BOARD_H
  edge_t d= flip_d(comp);
  variants[count++]= d;
  variants[count++]= flip_h(d);
  variants[count++]= flip_v(d);
  variants[count++]= flip_h(flip_v(d)); // 反對角翻轉等價於此組合
#endif
  // [修正] 尋找正規化後數值最大的 (0 盡可能集中在低位元/左上角)
  // 將初始值設為最小 (全 0)
  edge_t max_comp= 0;
  for(int i= 0; i < count; ++i) {
    edge_t norm= normalize_component(variants[i]);
    if(norm > max_comp) { max_comp= norm; } // 改為大於
  }
  return max_comp;
}
} // namespace subboard
