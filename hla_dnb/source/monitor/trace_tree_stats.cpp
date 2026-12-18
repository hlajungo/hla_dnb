#include "hla_dnb/monitor/trace_tree_stats.hpp"
#include <algorithm>
#include <iostream>
namespace hla_dnb::monitor {
void Trace_tree_stats::on_search_start(int /*depth*/, int /*initial_empty_edges*/) {
  reset();
}
void Trace_tree_stats::on_search_end() {
  if(!logger) return;
  // 將少數僅有 TT 命中紀錄但尚未推入雙緩衝的殘餘節點一併推入
  for(auto& kv: active_entries) {
    if(flushed_boards.find(kv.first) == flushed_boards.end()) {
      logger->push(kv.second);
      flushed_boards.insert(kv.first);
    }
  }
  active_entries.clear();
  // 執行雙緩衝清空、合併 extra_visits、O(N) 排序與 Header 回填
  logger->finalize_and_sort(header, extra_visits, pv_boards);
}
core::edge_t Trace_tree_stats::on_tree_node_enter(core::edge_t actual_board) {
  core::edge_t vid= current_visit_counter++;
  if(vid > 0 && vid % 1000000 == 0) {
    std::cout << "[TREE TRACE HEARTBEAT] Visited " << static_cast<uint64_t>(vid)
              << " nodes so far...\n";
  }
  if(flushed_boards.find(actual_board) == flushed_boards.end() &&
      active_entries.find(actual_board) == active_entries.end()) {
    trace::Trace_tree_entry entry;
    entry.reset();
    entry.board= actual_board;
    active_entries.emplace(actual_board, entry);
  }
  return vid;
}
void Trace_tree_stats::on_tree_node_masks(core::edge_t actual_board,
    const eval::Isomorphic_prune_masks& iso_masks, core::edge_t evaluated_mask,
    core::edge_t ab_unexplored_mask) {
  auto it= active_entries.find(actual_board);
  if(it != active_entries.end()) {
    auto& entry= it->second;
    entry.evaluated_moves_mask= evaluated_mask;
    entry.corner_pruned_mask= iso_masks.corner_mask;
    entry.sym_h_pruned_mask= iso_masks.hor_mask;
    entry.sym_v_pruned_mask= iso_masks.ver_mask;
    entry.sym_diag_pruned_mask= iso_masks.diag_mask;
    entry.sym_antidiag_pruned_mask= iso_masks.antidiag_mask;
    entry.ab_unexplored_mask= ab_unexplored_mask;
  }
}
void Trace_tree_stats::on_tree_node_exit(core::edge_t actual_board, core::edge_t visit_id,
    trace::Visited_status status, tt::Bound bound_type, int val) {
  if(bound_type == tt::Bound::NO) return;
  // 若該盤面先前已完成展開並推入雙緩衝隊列，本次來訪記為附加事件
  if(flushed_boards.find(actual_board) != flushed_boards.end()) {
    extra_visits[actual_board].emplace_back(visit_id, status);
    return;
  }
  auto it= active_entries.find(actual_board);
  if(it == active_entries.end()) {
    trace::Trace_tree_entry entry;
    entry.reset();
    entry.board= actual_board;
    it= active_entries.emplace(actual_board, entry).first;
  }
  auto& entry= it->second;
  entry.add_visit(visit_id, status);
  // 依據 tt::Bound 明確分配邊界，無窮大使用 ai::INF (64)
  const auto clamped_val=
      static_cast<core::relative_score_t>(std::clamp(val, -ai::INF, ai::INF));
  const auto inf_bound= static_cast<core::relative_score_t>(ai::INF);
  switch(bound_type) {
  case tt::Bound::EXACT:
    entry.alpha= clamped_val;
    entry.beta= clamped_val;
    break;
  case tt::Bound::UPPER: // Fail-Low: 真實分數 <= val
    entry.alpha= -inf_bound;
    entry.beta= clamped_val;
    break;
  case tt::Bound::LOWER: // Fail-High / 啟發式剪枝截斷: 真實分數 >= val
    entry.alpha= clamped_val;
    entry.beta= inf_bound;
    break;
  default: break;
  }
  if(logger) { logger->push(entry); }
  flushed_boards.insert(actual_board);
  active_entries.erase(it);
}
void Trace_tree_stats::on_tree_pv_extracted(
    const core::Position& root_state, const std::vector<int>& pv_moves) {
  pv_boards.clear();
  core::Position cur= root_state;
  pv_boards.push_back(cur.edges);
  for(int mv: pv_moves) {
    if(pv_boards.size() >= core::NUM_EDGES) break;
    cur.make_move(mv);
    pv_boards.push_back(cur.edges);
  }
}
void Trace_tree_stats::reset() {
  header.reset(core::BOARD_H, core::BOARD_W);
  active_entries.clear();
  flushed_boards.clear();
  extra_visits.clear();
  pv_boards.clear();
  current_visit_counter= 0;
  reset_tt();
  reset_stuck_board();
}
} // namespace hla_dnb::monitor
