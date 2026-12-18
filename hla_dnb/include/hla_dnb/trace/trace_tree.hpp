#pragma once
#include "hla_dnb/ai/ai_config.hpp"
#include "hla_dnb/core/position.hpp"
#include <cstddef>
#include <cstdint>
namespace hla_dnb::trace {
enum Edge_order_type : uint8_t {
  ROW_MAJOR_H_THEN_V= 0, // 先水平後垂直，由左至右、上至下
};
enum class Visited_status : uint8_t {
  INVALID= 0, // 未初始化
  SEARCH_COMPLETED, // 內部節點完整遍歷所有未剪枝子邊，成功計算最佳分並寫入 TT
  LEAF_TERMINAL,       // state.is_terminal() == true (盤面滿 / 達到終局)
  LEAF_DEPTH_ZERO,     // depth <= 0 觸發的深度限制截斷
  TT_HIT_EXACT,        // 命中 TT 且 bound == EXACT，直接返回 value
  TT_HIT_ALPHA_CUTOFF, // 命中 TT (LOWER bound) 抬高 alpha 後使 alpha >= beta
  TT_HIT_BETA_CUTOFF,  // 命中 TT (UPPER bound) 壓低 beta 後使 alpha >= beta
  SD2_SOLVED,          // 殘局拓撲求解器直接得出確定勝負分數並寫入 TT
  CUTOFF_BY_TT_MOVE, // 評估 TT 推薦走步 (tt_best_move) 後立即觸發 alpha >= beta
  CUTOFF_BY_DEG3,    // 評估度數 3 (deg3_mask，吃分格) 走步時觸發截斷
  CUTOFF_BY_DEG1_INNER, // 評估內部度數 1 (deg1_inner_mask) 走步時觸發截斷
  CUTOFF_BY_DEG1_OUTER, // 評估外部度數 1 (deg1_outer_mask) 走步時觸發截斷
  CUTOFF_BY_DEG0_INNER, // 評估內部度數 0 (deg0_inner_mask) 走步時觸發截斷
  CUTOFF_BY_DEG0_OUTER, // 評估外部度數 0 (deg0_outer_mask) 走步時觸發截斷
  CUTOFF_BY_DEG2, // 評估度數 2 (deg2_mask，危險送分邊) 走步時觸發截斷
  TIMEOUT,        // 看門狗計時器 global_stop 觸發中斷
  ERROR_EMPTY_LEGAL_MASK,  // 非 terminal 且 depth > 0，但 legal_move_mask 為 0
  ERROR_FILTER_MOVES_EMPTY // 經過 Board_isomorphic::filter_moves 後遮罩意外為 0
};
#pragma pack(push, 1)
struct Trace_tree_entry {
  // 盤面與搜尋邊界
  core::edge_t board;           // Canonical Bitboard 盤面
  core::relative_score_t alpha; // 節點最終/更新後的 alpha
  core::relative_score_t beta;  // 節點最終/更新後的 beta
  // 靜態剪枝與展開邊遮罩
  core::edge_t evaluated_moves_mask;     // 實際呼叫 evaluate_move 的邊遮罩
  core::edge_t corner_pruned_mask;       // 角落規則去除的邊
  core::edge_t sym_h_pruned_mask;        // 水平對稱過濾去除的邊
  core::edge_t sym_v_pruned_mask;        // 垂直對稱過濾去除的邊
  core::edge_t sym_diag_pruned_mask;     // 主對角線對稱過濾去除的邊
  core::edge_t sym_antidiag_pruned_mask; // 副對角線對稱過濾去除的邊
  core::edge_t ab_unexplored_mask;       // 因 Alpha-Beta 截斷未探索的剩餘邊
  // 動態父節點來訪歷史 (長度固定為 NUM_EDGES，未滿填 -1 / INVALID)
  core::edge_t visited_id[core::NUM_EDGES];
  Visited_status visited_status[core::NUM_EDGES];
  void reset();
  bool add_visit(core::edge_t vid, Visited_status status);
};
// 新增：自描述的欄位結構，讓外部語言（如 JS/Python）不需猜測位移與型別大小
struct Entry_schema {
  uint16_t board_offset;
  uint16_t alpha_offset;
  uint16_t beta_offset;
  uint16_t score_offset;
  uint16_t evaluated_moves_mask_offset;
  uint16_t corner_pruned_mask_offset;
  uint16_t sym_h_pruned_mask_offset;
  uint16_t sym_v_pruned_mask_offset;
  uint16_t sym_diag_pruned_mask_offset;
  uint16_t sym_antidiag_pruned_mask_offset;
  uint16_t ab_unexplored_mask_offset;
  uint16_t visited_id_offset;
  uint16_t visited_status_offset;
};
struct Trace_tree_header {
  // 全域尺寸自描述 (確保外部能正確算出總節點數)
  uint32_t header_size; // 整個 Header 的總位元組數
  uint32_t entry_size;  // 單一 Entry 的總位元組數
  uint8_t h;                     // 盤面高度
  uint8_t w;                     // 盤面寬度
  uint8_t edge_t_size;           // sizeof(core::edge_t)
  uint8_t relative_score_t_size; // sizeof(core::relative_score_t)
  uint8_t edge_order_type;       // 邊編號規則 (0: 先水平後垂直)
  // 欄位描述表 (Metadata)
  Entry_schema schema;
  // 空邊數起始點 -> Entry Index 映射表 (0 ~ NUM_EDGES)
  core::edge_t mapping_table[core::NUM_EDGES + 1];
  // PV 主變例路徑 (以 score == -ai::INF 作為終止標記)
  Trace_tree_entry pv_nodes[core::NUM_EDGES];
  void reset(uint8_t board_h, uint8_t board_w);
};
#pragma pack(pop)
} // namespace hla_dnb::trace
