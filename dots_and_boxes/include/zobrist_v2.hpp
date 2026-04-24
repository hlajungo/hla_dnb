#pragma once
#include "game.hpp"
#include <random>
/* 把 Game_state 變成大致不衝突的 uint64_t 哈希
 */
class Zobrist_v2 {
private:
  static void init_hash() {
    std::mt19937_64 rng(seed);
    for(int i= 0; i < NUM_EDGES; ++i) {
      do { edge_hash[i]= rng(); } while(edge_hash[i] == 0);
    }
  }
  inline static const bool is_initialized= []() {
    init_hash();
    return true;
  }();
public:
  Zobrist_v2()= delete;
  static uint64_t hash(const Game_state& st) {
    uint64_t hash= 0;
    for(size_t idx= st.edges._Find_first(); idx < NUM_EDGES;
        idx= st.edges._Find_next(idx)) {
      hash^= edge_hash[idx];
    }
    return hash;
  }
private:
  constexpr static int seed= SEED;
  inline static uint64_t edge_hash[NUM_EDGES];
};
