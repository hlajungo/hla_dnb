#pragma once
#include "hla_dnb/core/fixed_vector.hpp"
#include "hla_dnb/core/position.hpp"
#include <algorithm>
#include <array>
namespace hla_dnb::eval {
// 用來裝載分類好的 Bitboard 步法
struct Ordered_moves2 {
  core::edge_t deg3_mask;       // 得分步 (deg 3)
  core::edge_t deg1_inner_mask; // 安全步 (deg 1) - 內部邊 (高機率切割棋盤)
  core::edge_t deg1_outer_mask; // 安全步 (deg 1) - 邊界邊
  core::edge_t deg0_inner_mask; // 安全步 (deg 0) - 內部邊 (高機率切割棋盤)
  core::edge_t deg0_outer_mask; // 安全步 (deg 0) - 邊界邊
  core::edge_t deg2_mask;       // 送分步 (deg 2)
};
// 內部邊就是非邊界邊
inline constexpr core::edge_t INNER_EDGES_MASK= ~core::BOUNDARY_EDGES_MASK;
// --- 預計算：每一條邊距離棋盤中心的距離平方 (用於螺旋排序) ---
inline constexpr std::array<float, core::NUM_EDGES> EDGE_CENTER_DIST= []() constexpr {
  std::array<float, core::NUM_EDGES> dists{};
  float center_y= core::BOARD_H / 2.0f;
  float center_x= core::BOARD_W / 2.0f;
  for(int i= 0; i < core::NUM_EDGES; ++i) {
    float y= 0, x= 0;
    if(i < core::NUM_H_EDGES) {
      // 橫向邊的幾何中心：y 落在格線上，x 落在格子中間 (+0.5)
      int r= i / core::BOARD_W;
      int c= i % core::BOARD_W;
      y= r;
      x= c + 0.5f;
    } else {
      // 縱向邊的幾何中心：y 落在格子中間 (+0.5)，x 落在格線上
      int v_idx= i - core::NUM_H_EDGES;
      int r= v_idx / (core::BOARD_W + 1);
      int c= v_idx % (core::BOARD_W + 1);
      y= r + 0.5f;
      x= c;
    }
    // 計算距離平方
    dists[i]= (y - center_y) * (y - center_y) + (x - center_x) * (x - center_x);
  }
  return dists;
}();
/* 極速分類：deg3 > 內部安全步 > 外部安全步 > deg2
 * 透過優先走 INNER_EDGES_MASK，誘導 AI 提早建牆切割子棋盤！
 */
inline Ordered_moves2 get_deg3012_moves(
    const core::Position& st, core::edge_t legal_moves) {
  core::edge_t deg3_mask= 0;
  core::edge_t deg2_mask= 0;
  core::edge_t deg1_mask= 0;
  core::edge_t deg0_mask= 0;
  // 1. 遍歷所有格子，快速找出處於臨界狀態的格子
  for(int i= 0; i < core::NUM_BOXES; ++i) {
    int deg= core::Position::get_edge_num(st.edges & core::BOX_MASKS[i]);
    if(deg == 3) {
      deg3_mask|= core::BOX_MASKS[i];
    } else if(deg == 2) {
      deg2_mask|= core::BOX_MASKS[i];
    } else if(deg == 1) {
      deg1_mask|= core::BOX_MASKS[i];
    } else if(deg == 0) {
      deg0_mask|= core::BOX_MASKS[i];
    }
  }
  Ordered_moves2 res;
  // 2. 得分步
  res.deg3_mask= deg3_mask & legal_moves;
  // 3. 送分步 (剔除得分步)
  res.deg2_mask= (deg2_mask & legal_moves) & ~res.deg3_mask;
  // 4. 基礎安全步 (剔除危險與得分步)
  core::edge_t safe_deg1= (deg1_mask & legal_moves) & ~res.deg3_mask & ~res.deg2_mask;
  core::edge_t safe_deg0=
      (deg0_mask & legal_moves) & ~res.deg3_mask & ~res.deg2_mask & ~safe_deg1;
  // 5. 【終極切割優化】將安全步拆分為內部與外部
  res.deg1_inner_mask= safe_deg1 & INNER_EDGES_MASK;
  res.deg1_outer_mask= safe_deg1 & core::BOUNDARY_EDGES_MASK;
  res.deg0_inner_mask= safe_deg0 & INNER_EDGES_MASK;
  res.deg0_outer_mask= safe_deg0 & core::BOUNDARY_EDGES_MASK;
  return res;
}
// 編譯期/初始化期算好絕對的螺旋順序
inline const std::array<int, core::NUM_EDGES> PRECOMPUTED_SPIRAL= []() {
  std::array<int, core::NUM_EDGES> arr{};
  for(int i= 0; i < core::NUM_EDGES; ++i) arr[i]= i;
  std::sort(arr.begin(), arr.end(),
      [](int a, int b) { return EDGE_CENTER_DIST[a] < EDGE_CENTER_DIST[b]; });
  return arr;
}();
/* 螺旋狀 Move Ordering
 * 接收一個遮罩，將其轉換為由中心向外 (Inside-Out) 展開的下棋序列。
 */
inline core::Fixed_vector<int, core::NUM_EDGES> get_spiral_order(
    core::edge_t moves, bool inside_out= true) {
  core::Fixed_vector<int, core::NUM_EDGES> move_list;
  // 萃取所有合法邊
  while(moves) { move_list.push_back(core::Position::pop_lsb(moves)); }
  // 根據邊界中心的距離進行排序
  if(inside_out) {
    std::sort(move_list.begin(), move_list.end(),
        [](int a, int b) { return EDGE_CENTER_DIST[a] < EDGE_CENTER_DIST[b]; });
  } else {
    std::sort(move_list.begin(), move_list.end(),
        [](int a, int b) { return EDGE_CENTER_DIST[a] > EDGE_CENTER_DIST[b]; });
  }
  return move_list;
}
} // namespace hla_dnb::eval
