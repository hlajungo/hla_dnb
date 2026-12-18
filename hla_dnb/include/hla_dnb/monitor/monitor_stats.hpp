#pragma once
#include "hla_dnb/core/board_config.hpp"
#include "hla_dnb/core/position.hpp"
#include "hla_dnb/monitor/dummy_stats.hpp"
#include "hla_dnb/monitor/stuck_board_stats.hpp"
#include "hla_dnb/monitor/tt_stats.hpp"
//#include "hla_dnb/trace/trace_logger.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <unordered_set>
namespace hla_dnb::monitor {
struct Monitor_stats: public Tt_stats,
                      public Stuck_board_stats,
                      public Dummy_tree_trace_stats {
  static constexpr int MAX_DEPTH= 128;
  long long visited_nodes= 0;
  long long interior_nodes= 0;
  long long ab_cutoffs= 0;
  long long total_cutoff_index= 0;
  long long total_moves_evaluated= 0;
  long long leaf_nodes= 0;
  std::unordered_set<uint64_t> unique_state_set;
  long long interior_nodes_at[MAX_DEPTH]= { 0 };
  long long ab_cutoffs_at[MAX_DEPTH]= { 0 };
  long long total_cutoff_index_at[MAX_DEPTH]= { 0 };
  long long total_moves_evaluated_at[MAX_DEPTH]= { 0 };
  int search_depth= 0;
  int move_size= 0;
  int max_reached_depth= 0;
  std::chrono::time_point<std::chrono::steady_clock> start_time;
  std::chrono::time_point<std::chrono::steady_clock> end_time;
  bool is_running= false;
  inline void on_search_start(int start_depth, int initial_empty_edges) {
    reset();
    search_depth= start_depth;
    move_size= initial_empty_edges;
    max_reached_depth= start_depth;
    start_time= std::chrono::steady_clock::now();
    is_running= true;
  }
  inline void on_search_end() {
    end_time= std::chrono::steady_clock::now();
    is_running= false;
  }
  inline void on_node_visit(int depth) {
    visited_nodes++;
    if(depth < max_reached_depth) max_reached_depth= depth;
  }
  inline void on_unique_state_seen(uint64_t current_edge) {
    unique_state_set.insert(current_edge);
  }
  inline void on_leaf_node() { leaf_nodes++; }
  inline void on_interior_node(int depth) {
    interior_nodes++;
    if(depth >= 0 && depth < MAX_DEPTH) interior_nodes_at[depth]++;
  }
  inline void on_move_evaluated(int depth) {
    total_moves_evaluated++;
    if(depth >= 0 && depth < MAX_DEPTH) total_moves_evaluated_at[depth]++;
  }
  inline void on_ab_cutoff(int move_index, int depth) {
    ab_cutoffs++;
    total_cutoff_index+= move_index;
    if(depth >= 0 && depth < MAX_DEPTH) {
      ab_cutoffs_at[depth]++;
      total_cutoff_index_at[depth]+= move_index;
    }
  }
  template<typename T>
  inline void on_tt_write(core::edge_t /*board*/, int /*bound_type*/, T /*score*/) const {
  }
  double get_elapsed_seconds() const {
    auto end= is_running ? std::chrono::steady_clock::now() : end_time;
    std::chrono::duration<double> elapsed= end - start_time;
    return elapsed.count();
  }
  long long get_nps() const {
    double seconds= get_elapsed_seconds();
    return (seconds > 0.0) ? static_cast<long long>(visited_nodes / seconds) : 0;
  }
  double get_average_cutoff_index() const {
    return (ab_cutoffs > 0) ? static_cast<double>(total_cutoff_index) / ab_cutoffs : 0.0;
  }
  double get_true_moves_per_node() const {
    return (interior_nodes > 0)
               ? static_cast<double>(total_moves_evaluated) / interior_nodes
               : 0.0;
  }
  double get_effective_branching_factor() const {
    return (search_depth > 0 && visited_nodes > 0)
               ? std::pow(static_cast<double>(visited_nodes), 1.0 / search_depth)
               : 0.0;
  }
  void print() const {
    std::cout << std::fixed << std::setprecision(2) << "=== Search Statistics ===\n"
              << "Board Size     : " << core::BOARD_H << " x " << core::BOARD_W << "\n"
              << "Empty Edges    : " << move_size << "\n"
              << "Depth          : " << search_depth << "\n"
              << "Time Elapsed   : " << get_elapsed_seconds() << " s\n"
              << "Visited Nodes  : " << visited_nodes << "\n"
              << "Unique Node    : " << unique_state_set.size() << "\n"
              << "Leaf Nodes     : " << leaf_nodes << "\n"
              << "NPS            : " << get_nps() << "\n"
              << "Eff Branching  : " << get_effective_branching_factor() << "\n"
              << "A-B Cutoffs    : " << ab_cutoffs << "\n"
              << "Avg Cutoff Idx : " << get_average_cutoff_index() << "\n"
              << "True Moves/Node: " << get_true_moves_per_node() << "\n"
              << "\n--- Depth-Stratified Profiling ---\n"
              << "Depth | Int. Nodes | Cutoffs    | Avg Cutoff Idx | True Moves/Node\n"
              << "--------------------------------------------------------------\n";
    int start_d= std::min(search_depth, MAX_DEPTH - 1);
    for(int d= start_d; d >= 0; --d) {
      if(interior_nodes_at[d] > 0) {
        double avg_cutoff=
            (ab_cutoffs_at[d] > 0)
                ? static_cast<double>(total_cutoff_index_at[d]) / ab_cutoffs_at[d]
                : 0.0;
        double moves_per_node=
            static_cast<double>(total_moves_evaluated_at[d]) / interior_nodes_at[d];
        std::cout << std::setw(5) << d << " | " << std::setw(10) << interior_nodes_at[d]
                  << " | " << std::setw(10) << ab_cutoffs_at[d] << " | " << std::setw(14)
                  << avg_cutoff << " | " << std::setw(15) << moves_per_node << "\n";
      }
    }
    std::cout << "=================================\n";
  }
  void reset() {
    visited_nodes= 0;
    interior_nodes= 0;
    ab_cutoffs= 0;
    total_cutoff_index= 0;
    total_moves_evaluated= 0;
    leaf_nodes= 0;
    unique_state_set.clear();
    std::fill(std::begin(interior_nodes_at), std::end(interior_nodes_at), 0);
    std::fill(std::begin(ab_cutoffs_at), std::end(ab_cutoffs_at), 0);
    std::fill(std::begin(total_cutoff_index_at), std::end(total_cutoff_index_at), 0);
    std::fill(
        std::begin(total_moves_evaluated_at), std::end(total_moves_evaluated_at), 0);
    search_depth= 0;
    max_reached_depth= 0;
    is_running= false;
    reset_tt();
    reset_stuck_board();
  }
};
}; // namespace hla_dnb::monitor
