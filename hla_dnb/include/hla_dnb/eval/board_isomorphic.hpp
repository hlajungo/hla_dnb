#pragma once
#include "hla_dnb/core/position.hpp"
#include <algorithm>
#include <vector>
namespace hla_dnb::eval {
struct Isomorphic_prune_masks {
  core::edge_t corner_mask= 0;
  core::edge_t hor_mask= 0;
  core::edge_t ver_mask= 0;
  core::edge_t diag_mask= 0;
  core::edge_t antidiag_mask= 0;
};
class Board_isomorphic {
public:
  static void filter_moves(const core::Position& st, core::edge_t& moves) {
    if(!moves) return;
    core::edge_t rm_mask= 0;
    corner(st, rm_mask);
    hor(st, moves, rm_mask);
    ver(st, moves, rm_mask);
    diagonal(st, moves, rm_mask);
    antidiagonal(st, moves, rm_mask);
    moves&= ~rm_mask;
  }
  static Isomorphic_prune_masks filter_moves_detailed(
      const core::Position& st, core::edge_t& moves) {
    Isomorphic_prune_masks masks{};
    if(!moves) return masks;
    core::edge_t cumulative_rm= 0;
    core::edge_t prev_rm= 0;
    corner(st, cumulative_rm);
    masks.corner_mask= (cumulative_rm ^ prev_rm) & moves;
    prev_rm= cumulative_rm;
    hor(st, moves, cumulative_rm);
    masks.hor_mask= (cumulative_rm ^ prev_rm) & moves;
    prev_rm= cumulative_rm;
    ver(st, moves, cumulative_rm);
    masks.ver_mask= (cumulative_rm ^ prev_rm) & moves;
    prev_rm= cumulative_rm;
    diagonal(st, moves, cumulative_rm);
    masks.diag_mask= (cumulative_rm ^ prev_rm) & moves;
    prev_rm= cumulative_rm;
    antidiagonal(st, moves, cumulative_rm);
    masks.antidiag_mask= (cumulative_rm ^ prev_rm) & moves;
    moves&= ~cumulative_rm;
    return masks;
  }
  // 將 restore 改造為傳入原始分數陣列，完全切斷對 ai::Search_result 的依賴
  template<typename ScoreContainer>
  static void restore_scores(
      const core::Position& st, ScoreContainer& scores, int inf_val) {
    bool changed= true;
    while(changed) {
      changed= false;
      auto restore_corner= [&](int e1, int e2) {
        if(!core::Position::test_bit(st.edges, e1) &&
            !core::Position::test_bit(st.edges, e2)) {
          if(scores[e1] == -inf_val && scores[e2] != -inf_val) {
            scores[e1]= scores[e2];
            changed= true;
          } else if(scores[e2] == -inf_val && scores[e1] != -inf_val) {
            scores[e2]= scores[e1];
            changed= true;
          }
        }
      };
      restore_corner(0, core::NUM_H_EDGES);
      restore_corner(core::BOARD_W - 1, core::NUM_H_EDGES + core::BOARD_W);
      restore_corner(core::BOARD_H * core::BOARD_W,
          core::NUM_H_EDGES + (core::BOARD_H - 1) * (core::BOARD_W + 1));
      restore_corner(core::BOARD_H * core::BOARD_W + core::BOARD_W - 1,
          core::NUM_H_EDGES + core::BOARD_H * (core::BOARD_W + 1) - 1);
      if(is_hor_symmetric(st)) {
        for(int i= 0; i < core::NUM_EDGES; ++i) {
          int mirror= get_hor_mirror(i);
          if(scores[i] == -inf_val && scores[mirror] != -inf_val) {
            scores[i]= scores[mirror];
            changed= true;
          }
        }
      }
      if(is_ver_symmetric(st)) {
        for(int i= 0; i < core::NUM_EDGES; ++i) {
          int mirror= get_ver_mirror(i);
          if(scores[i] == -inf_val && scores[mirror] != -inf_val) {
            scores[i]= scores[mirror];
            changed= true;
          }
        }
      }
      if constexpr(core::BOARD_W == core::BOARD_H) {
        if(is_diag_symmetric(st)) {
          for(int i= 0; i < core::NUM_EDGES; ++i) {
            int mirror= get_diag_mirror(i);
            if(scores[i] == -inf_val && scores[mirror] != -inf_val) {
              scores[i]= scores[mirror];
              changed= true;
            }
          }
        }
        if(is_antidiag_symmetric(st)) {
          for(int i= 0; i < core::NUM_EDGES; ++i) {
            int mirror= get_antidiag_mirror(i);
            if(scores[i] == -inf_val && scores[mirror] != -inf_val) {
              scores[i]= scores[mirror];
              changed= true;
            }
          }
        }
      }
    }
  }
  // 暴露單步對稱過濾子函式供外部手動調用
  static void corner(const core::Position& st, core::edge_t& rm_mask) {
    int tl_h= 0, tl_v= core::NUM_H_EDGES;
    if(!core::Position::test_bit(st.edges, tl_h) &&
        !core::Position::test_bit(st.edges, tl_v))
      core::Position::set_bit(rm_mask, tl_v);
    int tr_h= core::BOARD_W - 1, tr_v= core::NUM_H_EDGES + core::BOARD_W;
    if(!core::Position::test_bit(st.edges, tr_h) &&
        !core::Position::test_bit(st.edges, tr_v))
      core::Position::set_bit(rm_mask, tr_v);
    int bl_h= core::BOARD_H * core::BOARD_W,
        bl_v= core::NUM_H_EDGES + (core::BOARD_H - 1) * (core::BOARD_W + 1);
    if(!core::Position::test_bit(st.edges, bl_h) &&
        !core::Position::test_bit(st.edges, bl_v))
      core::Position::set_bit(rm_mask, bl_v);
    int br_h= core::BOARD_H * core::BOARD_W + core::BOARD_W - 1,
        br_v= core::NUM_H_EDGES + core::BOARD_H * (core::BOARD_W + 1) - 1;
    if(!core::Position::test_bit(st.edges, br_h) &&
        !core::Position::test_bit(st.edges, br_v))
      core::Position::set_bit(rm_mask, br_v);
  }
  static void hor(const core::Position& st, core::edge_t moves, core::edge_t& rm_mask) {
    if(!is_hor_symmetric(st)) return;
    while(moves) {
      int move= core::Position::pop_lsb(moves);
      if(core::Position::test_bit(rm_mask, move)) continue;
      int mirrored= get_hor_mirror(move);
      if(move != mirrored) core::Position::set_bit(rm_mask, std::max(move, mirrored));
    }
  }
  static void ver(const core::Position& st, core::edge_t moves, core::edge_t& rm_mask) {
    if(!is_ver_symmetric(st)) return;
    while(moves) {
      int move= core::Position::pop_lsb(moves);
      if(core::Position::test_bit(rm_mask, move)) continue;
      int mirrored= get_ver_mirror(move);
      if(move != mirrored) core::Position::set_bit(rm_mask, std::max(move, mirrored));
    }
  }
  static void diagonal(
      const core::Position& st, core::edge_t moves, core::edge_t& rm_mask) {
    if constexpr(core::BOARD_W != core::BOARD_H) return;
    if(!is_diag_symmetric(st)) return;
    while(moves) {
      int move= core::Position::pop_lsb(moves);
      if(core::Position::test_bit(rm_mask, move)) continue;
      int mirrored= get_diag_mirror(move);
      if(move != mirrored) core::Position::set_bit(rm_mask, std::max(move, mirrored));
    }
  }
  static void antidiagonal(
      const core::Position& st, core::edge_t moves, core::edge_t& rm_mask) {
    if constexpr(core::BOARD_W != core::BOARD_H) return;
    if(!is_antidiag_symmetric(st)) return;
    while(moves) {
      int move= core::Position::pop_lsb(moves);
      if(core::Position::test_bit(rm_mask, move)) continue;
      int mirrored= get_antidiag_mirror(move);
      if(move != mirrored) core::Position::set_bit(rm_mask, std::max(move, mirrored));
    }
  }
private:
  static inline int get_hor_mirror(int edge) {
    if(edge < core::NUM_H_EDGES) {
      int r= edge / core::BOARD_W;
      int c= edge % core::BOARD_W;
      return r * core::BOARD_W + (core::BOARD_W - 1 - c);
    } else {
      int v_idx= edge - core::NUM_H_EDGES;
      int r= v_idx / (core::BOARD_W + 1);
      int c= v_idx % (core::BOARD_W + 1);
      return core::NUM_H_EDGES + r * (core::BOARD_W + 1) + (core::BOARD_W - c);
    }
  }
  static inline int get_ver_mirror(int edge) {
    if(edge < core::NUM_H_EDGES) {
      int r= edge / core::BOARD_W;
      int c= edge % core::BOARD_W;
      return (core::BOARD_H - r) * core::BOARD_W + c;
    } else {
      int v_idx= edge - core::NUM_H_EDGES;
      int r= v_idx / (core::BOARD_W + 1);
      int c= v_idx % (core::BOARD_W + 1);
      return core::NUM_H_EDGES + (core::BOARD_H - 1 - r) * (core::BOARD_W + 1) + c;
    }
  }
  static inline int get_diag_mirror(int edge) {
    if(edge < core::NUM_H_EDGES) {
      int r= edge / core::BOARD_W;
      int c= edge % core::BOARD_W;
      return core::NUM_H_EDGES + c * (core::BOARD_W + 1) + r;
    } else {
      int v_idx= edge - core::NUM_H_EDGES;
      int r= v_idx / (core::BOARD_W + 1);
      int c= v_idx % (core::BOARD_W + 1);
      return c * core::BOARD_W + r;
    }
  }
  static inline int get_antidiag_mirror(int edge) {
    if(edge < core::NUM_H_EDGES) {
      int r= edge / core::BOARD_W;
      int c= edge % core::BOARD_W;
      int new_r= core::BOARD_W - 1 - c;
      int new_c= core::BOARD_W - r;
      return core::NUM_H_EDGES + new_r * (core::BOARD_W + 1) + new_c;
    } else {
      int v_idx= edge - core::NUM_H_EDGES;
      int r= v_idx / (core::BOARD_W + 1);
      int c= v_idx % (core::BOARD_W + 1);
      int new_r= core::BOARD_W - c;
      int new_c= core::BOARD_W - 1 - r;
      return new_r * core::BOARD_W + new_c;
    }
  }
  static bool is_hor_symmetric(const core::Position& st) {
    for(int i= 0; i < core::NUM_EDGES; ++i) {
      if(core::Position::test_bit(st.edges, i) &&
          !core::Position::test_bit(st.edges, get_hor_mirror(i))) {
        return false;
      }
    }
    return true;
  }
  static bool is_ver_symmetric(const core::Position& st) {
    for(int i= 0; i < core::NUM_EDGES; ++i) {
      if(core::Position::test_bit(st.edges, i) &&
          !core::Position::test_bit(st.edges, get_ver_mirror(i))) {
        return false;
      }
    }
    return true;
  }
  static bool is_diag_symmetric(const core::Position& st) {
    for(int i= 0; i < core::NUM_EDGES; ++i) {
      if(core::Position::test_bit(st.edges, i) &&
          !core::Position::test_bit(st.edges, get_diag_mirror(i))) {
        return false;
      }
    }
    return true;
  }
  static bool is_antidiag_symmetric(const core::Position& st) {
    if constexpr(core::BOARD_W != core::BOARD_H) return false;
    for(int i= 0; i < core::NUM_EDGES; ++i) {
      if(core::Position::test_bit(st.edges, i) &&
          !core::Position::test_bit(st.edges, get_antidiag_mirror(i))) {
        return false;
      }
    }
    return true;
  }
};
} // namespace hla_dnb::eval
