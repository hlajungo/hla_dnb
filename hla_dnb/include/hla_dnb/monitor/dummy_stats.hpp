#pragma once
#include "hla_dnb/core/position.hpp"
#include "hla_dnb/monitor/stuck_board_stats.hpp"
#include "hla_dnb/monitor/tt_stats.hpp"
#include "hla_dnb/trace/trace_tree.hpp"
#include "hla_dnb/tt/tt_global.hpp"
#include <cstdint>
#include <vector>
// 前置宣告 Isomorphic_prune_masks，避免循環相依
namespace hla_dnb::eval {
struct Isomorphic_prune_masks;
}
namespace hla_dnb::monitor {
struct Dummy_tree_trace_stats {
  inline core::edge_t on_tree_node_enter(core::edge_t /*canonical_board*/) { return 0; }
  inline void on_tree_node_masks(core::edge_t /*canonical_board*/,
      const eval::Isomorphic_prune_masks& /*iso_masks*/, core::edge_t /*evaluated_mask*/,
      core::edge_t /*ab_unexplored_mask*/) {}
  inline void on_tree_node_exit(core::edge_t /*actual_board*/, core::edge_t /*visit_id*/,
      trace::Visited_status /*status*/, tt::Bound /*bound_type*/, int /*val*/) {}
  inline void on_tree_pv_extracted(
      const core::Position& /*root_state*/, const std::vector<int>& /*pv_moves*/) {}
};
struct Dummy_stats: public Dummy_tt_stats,
                    public Dummy_stuck_board_stats,
                    public Dummy_tree_trace_stats {
  inline void on_search_start(int /*depth*/, int /*move_size*/) const {}
  inline void on_search_end() const {}
  inline void on_node_visit(int /*depth*/) const {}
  inline void on_unique_state_seen(uint64_t) const {}
  inline void on_leaf_node() {}
  inline void on_interior_node(int /*depth*/) const {}
  inline void on_move_evaluated(int /*depth*/) const {}
  inline void on_ab_cutoff(int /*move_index*/, int /*depth*/) const {}
  template<typename T> inline void on_tt_write(core::edge_t, int, T) {}
  inline void print() const {}
  inline void reset() const {}
};
} // namespace hla_dnb::monitor
