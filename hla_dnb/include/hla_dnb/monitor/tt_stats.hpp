#pragma once
#include <iostream>
namespace hla_dnb::monitor {
struct Dummy_tt_stats {
  inline void on_tt_lookup() {}
  inline void on_tt_collision() {}
  inline void on_tt_useful_hit() {}
  inline void on_tt_hit() {}
  inline void print_tt_stats() const {}
  inline void reset_tt() {}
};
struct Tt_stats {
  long long tt_lookups= 0;
  long long tt_hits= 0;
  long long tt_collisions= 0;
  long long tt_useful_hits= 0;
  inline void on_tt_lookup() { tt_lookups++; }
  inline void on_tt_collision() { tt_collisions++; }
  inline void on_tt_useful_hit() { tt_useful_hits++; }
  inline void on_tt_hit() { tt_hits++; }
  void print_tt_stats() const {
    double hit_rate=
        (tt_lookups > 0) ? (static_cast<double>(tt_hits) / tt_lookups * 100.0) : 0.0;
    double useful_rate=
        (tt_hits > 0) ? (static_cast<double>(tt_useful_hits) / tt_hits * 100.0) : 0.0;
    double collision_rate= (tt_lookups > 0)
                               ? (static_cast<double>(tt_collisions) / tt_lookups * 100.0)
                               : 0.0;
    std::cout << "\n--- Transposition Table Stats ---\n"
              << "Lookups       : " << tt_lookups << "\n"
              << "Hits (Total)  : " << tt_hits << " (" << hit_rate << " %)\n"
              << "Hits (Useful) : " << tt_useful_hits << " (" << useful_rate
              << " % of total hits)\n"
              << "Collisions    : " << tt_collisions << " (" << collision_rate << " %)\n"
              << "=================================\n";
  }
  void reset_tt() {
    tt_lookups= 0;
    tt_hits= 0;
    tt_collisions= 0;
    tt_useful_hits= 0;
  }
};
} // namespace hla_dnb::monitor
