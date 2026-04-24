#pragma once
#include "game.hpp"
#include <bitset>
class Symmetry_core {
public:
  static inline int hor_map[NUM_EDGES];    // 水平翻轉
  static inline int ver_map[NUM_EDGES];    // 垂直翻轉
  static inline int rot180_map[NUM_EDGES]; // 180度旋轉
  // 正方形專用
  static inline int diag_map[NUM_EDGES];     // 主對角線
  static inline int antidiag_map[NUM_EDGES]; // 副對角線
  static inline int rot90_map[NUM_EDGES];    // 順時針90度
  static inline int rot270_map[NUM_EDGES];   // 順時針270度
  static void init() {
    for(int i= 0; i < NUM_EDGES; ++i) {
      hor_map[i]= get_hor_mirror(i);
      ver_map[i]= get_ver_mirror(i);
      rot180_map[i]= get_hor_mirror(get_ver_mirror(i));
      if constexpr(BOARD_W == BOARD_H) {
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
  // 極速套用映射
  static std::bitset<NUM_EDGES> apply_map(
      const std::bitset<NUM_EDGES>& edges, const int* map) {
    std::bitset<NUM_EDGES> res;
    for(size_t i= edges._Find_first(); i < NUM_EDGES; i= edges._Find_next(i)) {
      res.set(map[i]);
    }
    return res;
  }
private:
  // --- 你之前寫好的映射邏輯 ---
  static inline int get_hor_mirror(int edge) {
    if(edge < NUM_H_EDGES) {
      return (edge / BOARD_W) * BOARD_W + (BOARD_W - 1 - edge % BOARD_W);
    } else {
      int v_idx= edge - NUM_H_EDGES;
      return NUM_H_EDGES + (v_idx / (BOARD_W + 1)) * (BOARD_W + 1) +
             (BOARD_W - v_idx % (BOARD_W + 1));
    }
  }
  static inline int get_ver_mirror(int edge) {
    if(edge < NUM_H_EDGES) {
      return (BOARD_H - edge / BOARD_W) * BOARD_W + (edge % BOARD_W);
    } else {
      int v_idx= edge - NUM_H_EDGES;
      return NUM_H_EDGES + (BOARD_H - 1 - v_idx / (BOARD_W + 1)) * (BOARD_W + 1) +
             (v_idx % (BOARD_W + 1));
    }
  }
  static inline int get_diag_mirror(int edge) { // 僅正方形
    if(edge < NUM_H_EDGES)
      return NUM_H_EDGES + (edge % BOARD_W) * (BOARD_W + 1) + (edge / BOARD_W);
    else
      return ((edge - NUM_H_EDGES) % (BOARD_W + 1)) * BOARD_W +
             ((edge - NUM_H_EDGES) / (BOARD_W + 1));
  }
  static inline int get_antidiag_mirror(int edge) { // 僅正方形
    if(edge < NUM_H_EDGES) {
      return NUM_H_EDGES + (BOARD_W - 1 - edge % BOARD_W) * (BOARD_W + 1) +
             (BOARD_W - edge / BOARD_W);
    } else {
      return (BOARD_W - (edge - NUM_H_EDGES) % (BOARD_W + 1)) * BOARD_W +
             (BOARD_W - 1 - (edge - NUM_H_EDGES) / (BOARD_W + 1));
    }
  }
};
class TT_isomorphic {
public:
  // 比較兩個 bitset (由於大小可能超過 64，提供安全比對)
  static bool is_less(const std::bitset<NUM_EDGES>& a, const std::bitset<NUM_EDGES>& b) {
    // 從最高位開始比，找到第一個不同的 bit
    for(int i= NUM_EDGES - 1; i >= 0; --i) {
      if(a[i] ^ b[i]) return b[i]; // 如果 b 是 1，代表 a < b
    }
    return false;
  }
  // 取得老大 (Canonical Edges)
  static std::bitset<NUM_EDGES> get_canonical_edges(const std::bitset<NUM_EDGES>& edges) {
    std::bitset<NUM_EDGES> canonical= edges;
    auto check_and_update= [&](const int* map) {
      auto sym_edges= Symmetry_core::apply_map(edges, map);
      if(is_less(sym_edges, canonical)) { canonical= sym_edges; }
    };
    // 長方形 & 正方形通用的 4 種變換
    check_and_update(Symmetry_core::hor_map);
    check_and_update(Symmetry_core::ver_map);
    check_and_update(Symmetry_core::rot180_map);
    // 正方形額外的 4 種變換 (補齊 D8 群)
    if constexpr(BOARD_W == BOARD_H) {
      check_and_update(Symmetry_core::diag_map);
      check_and_update(Symmetry_core::antidiag_map);
      check_and_update(Symmetry_core::rot90_map);
      check_and_update(Symmetry_core::rot270_map);
    }
    return canonical;
  }
  // 封裝給外部使用的 API
  static Game_state get_canonical_state(const Game_state& st) {
    Game_state canonical_st= st;
    // 因為 TT 的 Hash 只看 edges，我們只需要覆蓋 edges 即可
    canonical_st.edges= get_canonical_edges(st.edges);
    return canonical_st;
  }
};
