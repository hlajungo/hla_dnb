#include "hla_dnb/trace/trace_tree.hpp"
#include <cstddef> // 必須引入此標頭檔以支援 offsetof 巨集
namespace hla_dnb::trace {
void Trace_tree_entry::reset() {
  board= static_cast<core::edge_t>(-1);
  alpha= static_cast<core::relative_score_t>(-ai::INF);
  beta= static_cast<core::relative_score_t>(ai::INF);
  // 已移除 score 初始化
  evaluated_moves_mask= 0;
  corner_pruned_mask= 0;
  sym_h_pruned_mask= 0;
  sym_v_pruned_mask= 0;
  sym_diag_pruned_mask= 0;
  sym_antidiag_pruned_mask= 0;
  ab_unexplored_mask= 0;
  for(size_t i= 0; i < core::NUM_EDGES; ++i) {
    visited_id[i]= static_cast<core::edge_t>(-1);
    visited_status[i]= Visited_status::INVALID;
  }
}
bool Trace_tree_entry::add_visit(core::edge_t vid, Visited_status status) {
  for(size_t i= 0; i < core::NUM_EDGES; ++i) {
    if(visited_status[i] == Visited_status::INVALID) {
      visited_id[i]= vid;
      visited_status[i]= status;
      return true;
    }
  }
  return false;
}
void Trace_tree_header::reset(uint8_t board_h, uint8_t board_w) {
  h= board_h;
  w= board_w;
  edge_t_size= static_cast<uint8_t>(sizeof(core::edge_t));
  relative_score_t_size= static_cast<uint8_t>(sizeof(core::relative_score_t));
  edge_order_type= Edge_order_type::ROW_MAJOR_H_THEN_V;
  // 動態寫入編譯器計算出的總結構大小 (entry_size 將自動減小)
  header_size= static_cast<uint32_t>(sizeof(Trace_tree_header));
  entry_size= static_cast<uint32_t>(sizeof(Trace_tree_entry));
  // 利用 offsetof 自動產生欄位偏移量並寫入 Schema，供外部前端解耦使用
  schema.board_offset= static_cast<uint16_t>(offsetof(Trace_tree_entry, board));
  schema.alpha_offset= static_cast<uint16_t>(offsetof(Trace_tree_entry, alpha));
  schema.beta_offset= static_cast<uint16_t>(offsetof(Trace_tree_entry, beta));
  // 已移除 schema.score_offset
  schema.evaluated_moves_mask_offset=
      static_cast<uint16_t>(offsetof(Trace_tree_entry, evaluated_moves_mask));
  schema.corner_pruned_mask_offset=
      static_cast<uint16_t>(offsetof(Trace_tree_entry, corner_pruned_mask));
  schema.sym_h_pruned_mask_offset=
      static_cast<uint16_t>(offsetof(Trace_tree_entry, sym_h_pruned_mask));
  schema.sym_v_pruned_mask_offset=
      static_cast<uint16_t>(offsetof(Trace_tree_entry, sym_v_pruned_mask));
  schema.sym_diag_pruned_mask_offset=
      static_cast<uint16_t>(offsetof(Trace_tree_entry, sym_diag_pruned_mask));
  schema.sym_antidiag_pruned_mask_offset=
      static_cast<uint16_t>(offsetof(Trace_tree_entry, sym_antidiag_pruned_mask));
  schema.ab_unexplored_mask_offset=
      static_cast<uint16_t>(offsetof(Trace_tree_entry, ab_unexplored_mask));
  schema.visited_id_offset= static_cast<uint16_t>(offsetof(Trace_tree_entry, visited_id));
  schema.visited_status_offset=
      static_cast<uint16_t>(offsetof(Trace_tree_entry, visited_status));
  for(size_t i= 0; i <= core::NUM_EDGES; ++i) {
    mapping_table[i]= static_cast<core::edge_t>(-1);
  }
  for(size_t i= 0; i < core::NUM_EDGES; ++i) { pv_nodes[i].reset(); }
}
} // namespace hla_dnb::trace
