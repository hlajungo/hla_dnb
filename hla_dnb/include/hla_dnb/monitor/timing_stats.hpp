#pragma once
#include "hla_dnb/monitor/dummy_stats.hpp"
#include <chrono>
#include <iomanip>
#include <iostream>
namespace hla_dnb::monitor {
struct Timing_stats: public Dummy_stats {
  std::chrono::time_point<std::chrono::steady_clock> start_time;
  std::chrono::time_point<std::chrono::steady_clock> end_time;
  bool is_running= false;
  inline void on_search_start(int /*depth*/, int /*move_size*/) {
    reset();
    start_time= std::chrono::steady_clock::now();
    is_running= true;
  }
  inline void on_search_end() {
    end_time= std::chrono::steady_clock::now();
    is_running= false;
  }
  double get_elapsed_seconds() const {
    auto end= is_running ? std::chrono::steady_clock::now() : end_time;
    std::chrono::duration<double> elapsed= end - start_time;
    return elapsed.count();
  }
  inline void print() const {
    std::cout << std::fixed << std::setprecision(2) << "=== Search Statistics ===\n"
              << "Time Elapsed   : " << get_elapsed_seconds() << " s\n"
              << "=================================\n";
  }
  inline void reset() {
    is_running= false;
    reset_tt();
    reset_stuck_board();
  }
};
} // namespace hla_dnb::monitor
