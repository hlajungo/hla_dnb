#pragma once
#include <iostream>
namespace hla_dnb::monitor {
struct Dummy_stuck_board_stats {
  inline void on_stuck_board_check() const {}
  inline void on_stuck_board_detected() const {}
  inline void on_stuck_board_pruned(int) const {}
  inline void print_stuck_board_stats() const {}
  inline void reset_stuck_board() {}
};
struct Stuck_board_stats {
  long long stuck_board_checked= 0;
  long long stuck_board_detected= 0;
  long long stuck_board_pruned= 0;
  long long stuck_board_depth_reduced= 0;
  inline void on_stuck_board_check() { stuck_board_checked++; }
  inline void on_stuck_board_detected() { stuck_board_detected++; }
  inline void on_stuck_board_pruned(int move_size) {
    stuck_board_depth_reduced+= move_size;
    stuck_board_pruned++;
  }
  void print_stuck_board_stats() const {
    std::cout << "\n--- Stuck Board Stats ---\n"
              << "Checked       : " << stuck_board_checked << "\n"
              << "Detected      : " << stuck_board_detected << "\n"
              << "Pruned        : " << stuck_board_pruned << "\n"
              << "Depth Reduced : " << stuck_board_depth_reduced << "\n"
              << "=================================\n";
  }
  void reset_stuck_board() {
    stuck_board_checked= 0;
    stuck_board_detected= 0;
    stuck_board_pruned= 0;
    stuck_board_depth_reduced= 0;
  }
};
} // namespace hla_dnb::monitor
