#pragma once
#include "hla_dnb/core/board_config.hpp"
#include "hla_dnb/core/position.hpp"
#include "hla_dnb/eval/board_isomorphic.hpp"
#include "hla_dnb/monitor/dummy_stats.hpp"
#include "hla_dnb/trace/trace_logger.hpp"
#include "hla_dnb/trace/trace_tree.hpp"
#include "hla_dnb/tt/tt_global.hpp" // 引入 Bound 列舉
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace hla_dnb::monitor {

struct Trace_tree_stats: public Dummy_stats {
  trace::Trace_tree_logger* logger = nullptr;
  trace::Trace_tree_header header;

  std::unordered_map<core::edge_t, trace::Trace_tree_entry, trace::Edge_hash> active_entries;
  std::unordered_set<core::edge_t, trace::Edge_hash> flushed_boards;
  std::unordered_map<core::edge_t,
      std::vector<std::pair<core::edge_t, trace::Visited_status>>, trace::Edge_hash>
      extra_visits;

  std::vector<core::edge_t> pv_boards;
  core::edge_t current_visit_counter = 0;

  inline void set_logger(trace::Trace_tree_logger* l) { logger = l; }

  void on_search_start(int depth, int initial_empty_edges);
  void on_search_end();
  core::edge_t on_tree_node_enter(core::edge_t actual_board);
  void on_tree_node_masks(core::edge_t actual_board,
      const eval::Isomorphic_prune_masks& iso_masks, core::edge_t evaluated_mask,
      core::edge_t ab_unexplored_mask);

  // 替換：接收 tt::Bound 與 val，刪除獨立 score
  void on_tree_node_exit(core::edge_t actual_board, core::edge_t visit_id,
      trace::Visited_status status, tt::Bound bound_type, int val);

  void on_tree_pv_extracted(
      const core::Position& root_state, const std::vector<int>& pv_moves);
  void reset();
};

} // namespace hla_dnb::monitor
