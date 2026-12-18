#pragma once
#include "Game_state.hpp"
#include "TT_isomorphic.hpp"
#include <algorithm>
#include <cstdint>
class Subgame_encoder {
public:
  // 取得子棋局在全域 D8 映射下的最小絕對型態 (絕不平移)
  static edge_t get_canonical_subgame(edge_t comp_mask) {
    if(!comp_mask) return 0;
    edge_t best= comp_mask;
    auto check= [&](const int* map) {
      edge_t mapped= Symmetry_core::apply_map(comp_mask, map);
      if(mapped < best) best= mapped;
    };
    check(Symmetry_core::hor_map);
    check(Symmetry_core::ver_map);
    check(Symmetry_core::rot180_map);
    if constexpr(BOARD_W == BOARD_H) {
      check(Symmetry_core::diag_map);
      check(Symmetry_core::antidiag_map);
      check(Symmetry_core::rot90_map);
      check(Symmetry_core::rot270_map);
    }
    return best;
  }
};
