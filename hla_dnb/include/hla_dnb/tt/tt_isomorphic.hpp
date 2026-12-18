#pragma once
#include "hla_dnb/core/position.hpp"
namespace hla_dnb::tt {
class Symmetry_core {
public:
  static inline int hor_map[core::NUM_EDGES];    // 水平翻轉
  static inline int ver_map[core::NUM_EDGES];    // 垂直翻轉
  static inline int rot180_map[core::NUM_EDGES]; // 180度旋轉
  // 正方形專用
  static inline int diag_map[core::NUM_EDGES];     // 主對角線
  static inline int antidiag_map[core::NUM_EDGES]; // 副對角線
  static inline int rot90_map[core::NUM_EDGES];    // 順時針90度
  static inline int rot270_map[core::NUM_EDGES];   // 順時針270度
  static void init() {
    for(int i= 0; i < core::NUM_EDGES; ++i) {
      hor_map[i]= get_hor_mirror(i);
      ver_map[i]= get_ver_mirror(i);
      rot180_map[i]= get_hor_mirror(get_ver_mirror(i));
      if constexpr(core::BOARD_W == core::BOARD_H) {
        diag_map[i]= get_diag_mirror(i);
        antidiag_map[i]= get_antidiag_mirror(i);
        rot90_map[i]= get_diag_mirror(get_ver_mirror(i));
        rot270_map[i]= get_diag_mirror(get_hor_mirror(i));
      }
    }
  }
  inline static const bool is_initialized= []() {
    init();
    return true;
  }();
  // 極速套用映射 (Bitboard 版)
  static core::edge_t apply_map(core::edge_t edges, const int* map) {
    core::edge_t res= 0;
    // 使用硬體加速的 pop_lsb 只針對 1 的位元進行提取
    while(edges) {
      int bit= core::Position::pop_lsb(edges);
      core::Position::set_bit(res, map[bit]);
    }
    return res;
  }
private:
  // --- 鏡像邏輯 ---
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
      return core::NUM_H_EDGES + (core::BOARD_W - 1 - c) * (core::BOARD_W + 1) +
             (core::BOARD_W - r);
    } else {
      int v_idx= edge - core::NUM_H_EDGES;
      int r= v_idx / (core::BOARD_W + 1);
      int c= v_idx % (core::BOARD_W + 1);
      return (core::BOARD_W - c) * core::BOARD_W + (core::BOARD_W - 1 - r);
    }
  }
};
struct Canonical_info {
  core::Position canonical_state;
  const int* forward_map= nullptr; // 原始盤面 -> 老大盤面
  const int* inverse_map= nullptr; // 老大盤面 -> 原始盤面
};
class TT_isomorphic {
public:
  // 同時回傳 Canonical State 以及對應的轉換矩陣
  static Canonical_info get_canonical_info(const core::Position& st) {
    Canonical_info info;
    info.canonical_state= st;
    core::edge_t canonical_edges= st.edges;
    // f_map: 正向映射, i_map: 反向映射 (用來把老大盤面的座標轉回來)
    auto check_update= [&](const int* f_map, const int* i_map) {
      core::edge_t sym_edges= Symmetry_core::apply_map(st.edges, f_map);
      if(sym_edges < canonical_edges) {
        canonical_edges= sym_edges;
        info.forward_map= f_map;
        info.inverse_map= i_map;
      }
    };
    // 翻轉操作與 180 度旋轉，其反函數就是自己
    check_update(Symmetry_core::hor_map, Symmetry_core::hor_map);
    check_update(Symmetry_core::ver_map, Symmetry_core::ver_map);
    check_update(Symmetry_core::rot180_map, Symmetry_core::rot180_map);
    if constexpr(core::BOARD_W == core::BOARD_H) {
      check_update(Symmetry_core::diag_map, Symmetry_core::diag_map);
      check_update(Symmetry_core::antidiag_map, Symmetry_core::antidiag_map);
      // 注意：順時針 90 度的反向是 270 度，反之亦然
      check_update(Symmetry_core::rot90_map, Symmetry_core::rot270_map);
      check_update(Symmetry_core::rot270_map, Symmetry_core::rot90_map);
    }
    info.canonical_state.edges= canonical_edges;
    return info;
  }
};
} // namespace hla_dnb::tt
