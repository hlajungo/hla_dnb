#pragma once
#include "Game_state.hpp"
#include <vector>
class Nimstring_tt {
private:
  struct Entry {
    edge_t key= 0;
    int8_t sg_value= -1;
  };
  std::vector<Entry> table;
  size_t capacity_mask;
  inline size_t hash(edge_t key) const {
#if BOARD_W <= 5 && BOARD_H <= 5
    uint64_t k= key;
    k^= k >> 33;
    k*= 0xff51afd7ed558ccdULL;
    k^= k >> 33;
    k*= 0xc4ceb9fe1a85ec53ULL;
    k^= k >> 33;
    return static_cast<size_t>(k);
#else
    uint64_t low= static_cast<uint64_t>(key);
    uint64_t high= static_cast<uint64_t>(key >> 64);
    uint64_t k= low ^ (high * 0xc4ceb9fe1a85ec53ULL);
    k^= k >> 33;
    k*= 0xff51afd7ed558ccdULL;
    k^= k >> 33;
    return static_cast<size_t>(k);
#endif
  }
public:
  Nimstring_tt(size_t capacity= 1 << 20) {
    size_t cap= 1;
    while(cap < capacity) cap<<= 1;
    table.resize(cap);
    capacity_mask= cap - 1;
  }
  bool lookup(edge_t key, int& sg_val) const {
    size_t idx= hash(key) & capacity_mask;
    if(table[idx].key == key && table[idx].sg_value != -1) {
      sg_val= table[idx].sg_value;
      return true;
    }
    return false;
  }
  void store(edge_t key, int sg_val) {
    size_t idx= hash(key) & capacity_mask;
    table[idx].key= key;
    table[idx].sg_value= static_cast<int8_t>(sg_val);
  }
  void clear() { std::fill(table.begin(), table.end(), Entry{}); }
};
