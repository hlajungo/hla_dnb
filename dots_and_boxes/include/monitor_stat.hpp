#pragma once
#include "config.hpp"
#include <algorithm> // for std::fill
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
// 假設最大深度不會超過 128 (足以應付極大棋盤)
constexpr int MAX_STATS_DEPTH= 128;
// ==============================================================================
// Monitor_stats
// ==============================================================================
struct Monitor_stats {
  // --- 全域基礎計數器 ---
  long long visited_nodes= 0;
  long long interior_nodes= 0;
  long long ab_cutoffs= 0;
  long long total_cutoff_index= 0;
  long long total_moves_evaluated= 0;
  // --- 分層統計計數器 (Depth-Stratified) ---
  long long interior_nodes_at[MAX_STATS_DEPTH]= { 0 };
  long long ab_cutoffs_at[MAX_STATS_DEPTH]= { 0 };
  long long total_cutoff_index_at[MAX_STATS_DEPTH]= { 0 };
  long long total_moves_evaluated_at[MAX_STATS_DEPTH]= { 0 };
  // --- 狀態紀錄 ---
  int search_depth= 0;
  int move_size= 0;
  int max_reached_depth= 0;
  // --- 計時器 ---
  std::chrono::time_point<std::chrono::steady_clock> start_time;
  std::chrono::time_point<std::chrono::steady_clock> end_time;
  bool is_running= false;
  // --- Stuck Board 專用統計 ---
  long long stuck_board_checked= 0;
  long long stuck_board_detected= 0;
  long long stuck_board_pruned= 0;
  long long leaf_nodes= 0;
  long long stuck_board_depth_reduced= 0;
  // --- TT 專用統計 (新增) ---
  long long tt_lookups= 0;
  long long tt_hits= 0;
  long long tt_collisions= 0;
  long long tt_useful_hits= 0;
  // --------------------------------------------------------------------------
  // 攔截器 (Hooks)
  // --------------------------------------------------------------------------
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
    if(depth < max_reached_depth) { max_reached_depth= depth; }
  }
  inline void on_leaf_node() { leaf_nodes++; }
  inline void on_interior_node(int depth) {
    interior_nodes++;
    if(depth >= 0 && depth < MAX_STATS_DEPTH) { interior_nodes_at[depth]++; }
  }
  inline void on_move_evaluated(int depth) {
    total_moves_evaluated++;
    if(depth >= 0 && depth < MAX_STATS_DEPTH) { total_moves_evaluated_at[depth]++; }
  }
  inline void on_ab_cutoff(int move_index, int depth) {
    ab_cutoffs++;
    total_cutoff_index+= move_index;
    if(depth >= 0 && depth < MAX_STATS_DEPTH) {
      ab_cutoffs_at[depth]++;
      total_cutoff_index_at[depth]+= move_index;
    }
  }
  // --- Stuck Board Hooks ---
  inline void on_stuck_board_check() { stuck_board_checked++; }
  inline void on_stuck_board_detected() { stuck_board_detected++; }
  inline void on_stuck_board_pruned(int move_size) {
    stuck_board_depth_reduced+= move_size;
    stuck_board_pruned++;
  }
  // --- TT Hooks (新增) ---
  inline void on_tt_lookup() { tt_lookups++; }
  inline void on_tt_collision() { tt_collisions++; }
  inline void on_tt_useful_hit() { tt_useful_hits++; }
  inline void on_tt_hit() { tt_hits++; }
  // --------------------------------------------------------------------------
  // 計算屬性與輸出
  // --------------------------------------------------------------------------
  double get_elapsed_seconds() const {
    auto end= is_running ? std::chrono::steady_clock::now() : end_time;
    std::chrono::duration<double> elapsed= end - start_time;
    return elapsed.count();
  }
  long long get_nps() const {
    double seconds= get_elapsed_seconds();
    if(seconds > 0.0) { return static_cast<long long>(visited_nodes / seconds); }
    return 0;
  }
  double get_average_cutoff_index() const {
    if(ab_cutoffs > 0) { return static_cast<double>(total_cutoff_index) / ab_cutoffs; }
    return 0.0;
  }
  double get_true_moves_per_node() const {
    if(interior_nodes > 0) {
      return static_cast<double>(total_moves_evaluated) / interior_nodes;
    }
    return 0.0;
  }
  double get_effective_branching_factor() const {
    if(search_depth > 0 && visited_nodes > 0) {
      return std::pow(static_cast<double>(visited_nodes), 1.0 / search_depth);
    }
    return 0.0;
  }
  void print() const {
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "=== Search Statistics ===\n";
    std::cout << "Board Size     : " << BOARD_H << " x " << BOARD_W << "\n";
    std::cout << "Empty Edges    : " << move_size << "\n";
    std::cout << "Depth          : " << search_depth << "\n";
    std::cout << "Time Elapsed   : " << get_elapsed_seconds() << " s\n";
    std::cout << "Visited Nodes  : " << visited_nodes << "\n";
    std::cout << "NPS            : " << get_nps() << "\n";
    std::cout << "Eff Branching  : " << get_effective_branching_factor() << "\n";
    std::cout << "A-B Cutoffs    : " << ab_cutoffs << "\n";
    std::cout << "Avg Cutoff Idx : " << get_average_cutoff_index() << "\n";
    std::cout << "True Moves/Node: " << get_true_moves_per_node() << "\n";
    std::cout << "\n--- Depth-Stratified Profiling ---\n";
    std::cout << "Depth | Int. Nodes | Cutoffs    | Avg Cutoff Idx | True Moves/Node\n";
    std::cout << "--------------------------------------------------------------\n";
    for(int d= search_depth; d >= 0; --d) {
      if(interior_nodes_at[d] > 0) {
        double avg_cutoff= 0.0;
        if(ab_cutoffs_at[d] > 0) {
          avg_cutoff= static_cast<double>(total_cutoff_index_at[d]) / ab_cutoffs_at[d];
        }
        double moves_per_node=
            static_cast<double>(total_moves_evaluated_at[d]) / interior_nodes_at[d];
        std::cout << std::setw(5) << d << " | " << std::setw(10) << interior_nodes_at[d]
                  << " | " << std::setw(10) << ab_cutoffs_at[d] << " | " << std::setw(14)
                  << avg_cutoff << " | " << std::setw(15) << moves_per_node << "\n";
      }
    }
    std::cout << "=================================\n";
  }
  void print_stuck_board_stats() const {
    // ... 原本的 Stuck Board 輸出維持不變 ...
  }
  // --- 新增 TT 輸出 ---
  void print_tt_stats() const {
    double hit_rate=
        (tt_lookups > 0) ? (static_cast<double>(tt_hits) / tt_lookups * 100.0) : 0.0;
    double useful_rate=
        (tt_hits > 0) ? (static_cast<double>(tt_useful_hits) / tt_hits * 100.0) : 0.0;
    double collision_rate= (tt_lookups > 0)
                               ? (static_cast<double>(tt_collisions) / tt_lookups * 100.0)
                               : 0.0;
    std::cout << "\n--- Transposition Table Stats ---\n";
    std::cout << "Lookups       : " << tt_lookups << "\n";
    std::cout << "Hits (Total)  : " << tt_hits << " (" << hit_rate << " %)\n";
    std::cout << "Hits (Useful) : " << tt_useful_hits << " (" << useful_rate
              << " % of total hits)\n";
    std::cout << "Collisions    : " << tt_collisions << " (" << collision_rate << " %)\n";
    std::cout << "=================================\n";
  }
  void reset() {
    visited_nodes= 0;
    interior_nodes= 0;
    ab_cutoffs= 0;
    total_cutoff_index= 0;
    total_moves_evaluated= 0;
    leaf_nodes= 0;
    stuck_board_checked= 0;
    stuck_board_detected= 0;
    stuck_board_pruned= 0;
    std::fill(std::begin(interior_nodes_at), std::end(interior_nodes_at), 0);
    std::fill(std::begin(ab_cutoffs_at), std::end(ab_cutoffs_at), 0);
    std::fill(std::begin(total_cutoff_index_at), std::end(total_cutoff_index_at), 0);
    std::fill(
        std::begin(total_moves_evaluated_at), std::end(total_moves_evaluated_at), 0);
    // --- TT 重置 ---
    tt_lookups= 0;
    tt_hits= 0;
    tt_collisions= 0;
    tt_useful_hits= 0;
    search_depth= 0;
    max_reached_depth= 0;
    is_running= false;
  }
};
// ==============================================================================
// Dummy_stats
// ==============================================================================
struct Dummy_stats {
  inline void on_search_start(int /*depth*/, int /*move_size*/) const {}
  inline void on_search_end() const {}
  inline void on_node_visit(int /*depth*/) const {}
  inline void on_leaf_node() {}
  inline void on_interior_node(int /*depth*/) const {}
  inline void on_move_evaluated(int /*depth*/) const {}
  inline void on_ab_cutoff(int /*move_index*/, int /*depth*/) const {}
  // Stuck Board Hooks
  inline void on_stuck_board_check() const {}
  inline void on_stuck_board_detected() const {}
  inline void on_stuck_board_pruned(int) const {}
  // TT Hooks
  inline void on_tt_lookup() {}
  inline void on_tt_collision() {}
  inline void on_tt_useful_hit() {}
  inline void on_tt_hit() {}
  inline void print() const {}
  inline void print_stuck_board_stats() const {}
  void print_tt_stats() const {};
  inline void reset() const {}
};
/*
 */
struct Timing_stats {
  // --- 狀態紀錄 ---
  int search_depth= 0;
  int move_size= 0;
  int max_reached_depth= 0;
  // --- 計時器 ---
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
  inline void on_node_visit(int /*depth*/) const {}
  inline void on_leaf_node() {}
  inline void on_interior_node(int /*depth*/) const {}                 // [修改]
  inline void on_move_evaluated(int /*depth*/) const {}                // [修改]
  inline void on_ab_cutoff(int /*move_index*/, int /*depth*/) const {} // [修改]
  // --- 新增 Stuck Board Hooks ---
  inline void on_stuck_board_check() const {}
  inline void on_stuck_board_detected() const {}
  inline void on_stuck_board_pruned(int) const {}
  // TT Hooks
  inline void on_tt_lookup() {}
  inline void on_tt_collision() {}
  inline void on_tt_useful_hit() {}
  inline void on_tt_hit() {}
  void print() const {
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "=== Search Statistics ===\n";
    std::cout << "Board Size     : " << BOARD_H << " x " << BOARD_W << "\n";
    std::cout << "Move Size      : " << move_size << "\n";
    std::cout << "Depth          : " << search_depth << "\n";
    std::cout << "Time Elapsed   : " << get_elapsed_seconds() << " s\n";
    std::cout << "=================================\n";
  }
  inline void print_stuck_board_stats() const {}
  void print_tt_stats() const {};
  double get_elapsed_seconds() const {
    auto end= is_running ? std::chrono::steady_clock::now() : end_time;
    std::chrono::duration<double> elapsed= end - start_time;
    return elapsed.count();
  }
  void reset() {
    search_depth= 0;
    max_reached_depth= 0;
    is_running= false;
  }
};
