#pragma once
#include "Fixed_vector.hpp"
#include "Game_state.hpp"
#include "ai/ai_global.hpp"
#include "subboard.hpp" // 需要引入以使用 get_canonical_component
#include <algorithm>
#include <vector>
class Subboard_isomorphic {
public:
  // 介面改為接收預先算好的 Fixed_vector
  static void filter_moves(
      edge_t& moves, const Fixed_vector<Subboard_context, MAX_SUBBOARD>& sub_ctxs) {
    if(!moves) return;
    edge_t rm_mask= 0;
    // 1. 局部角落對稱 (適用於任何棋盤比例)
    filter_corner(moves, rm_mask);
    // 2. 基於子棋局的同構過濾與內部幾何對稱過濾
    Fixed_vector<edge_t, MAX_SUBBOARD> seen_canonicals;
    for(const auto& ctx: sub_ctxs) {
      bool is_duplicate= false;
      for(edge_t seen: seen_canonicals) {
        if(seen == ctx.canonical) {
          is_duplicate= true;
          break;
        }
      }
      if(is_duplicate) {
        // 同構複製體：將此子棋局內的所有可下空邊全部過濾掉
        rm_mask|= (ctx.clean_comp & moves);
      } else {
        // 首見的子棋局：加入名單，並檢查其「內部對稱性」
        seen_canonicals.push_back(ctx.canonical);
        edge_t available_moves_in_comp= ctx.clean_comp & moves;
        if(available_moves_in_comp) {
          // 若子棋局本身的形狀具備對稱性，則過濾其內部的多餘空邊
          if(check_sym_hor(ctx.clean_comp))
            filter_sym(available_moves_in_comp, rm_mask, get_hor_mirror);
          if(check_sym_ver(ctx.clean_comp))
            filter_sym(available_moves_in_comp, rm_mask, get_ver_mirror);
          if constexpr(BOARD_W == BOARD_H) {
            if(check_sym_diag(ctx.clean_comp))
              filter_sym(available_moves_in_comp, rm_mask, get_diag_mirror);
            if(check_sym_antidiag(ctx.clean_comp))
              filter_sym(available_moves_in_comp, rm_mask, get_antidiag_mirror);
          }
        }
      }
    }
    moves&= ~rm_mask;
  }
  static void restore(ai_global::Search_result& result, edge_t original_moves,
      const Fixed_vector<Subboard_context, MAX_SUBBOARD>& sub_ctxs) {
    auto& scores= result.all_move_scores;
    bool changed= true;
    while(changed) {
      changed= false;
      // 還原局部角落
      changed|= restore_corner(scores, original_moves);
      // 還原各子棋局內部的幾何對稱分數
      Fixed_vector<edge_t, MAX_SUBBOARD> seen_canonicals;
      for(const auto& ctx: sub_ctxs) {
        bool is_duplicate= false;
        for(edge_t seen: seen_canonicals) {
          if(seen == ctx.canonical) {
            is_duplicate= true;
            break;
          }
        }
        if(is_duplicate) {
          // 跨區塊的同構複製體被整塊剪枝，保留 -INF 即可。
          continue;
        }
        seen_canonicals.push_back(ctx.canonical);
        edge_t available_moves_in_comp= ctx.clean_comp & original_moves;
        if(available_moves_in_comp) {
          if(check_sym_hor(ctx.clean_comp))
            changed|= restore_sym(scores, available_moves_in_comp, get_hor_mirror);
          if(check_sym_ver(ctx.clean_comp))
            changed|= restore_sym(scores, available_moves_in_comp, get_ver_mirror);
          if constexpr(BOARD_W == BOARD_H) {
            if(check_sym_diag(ctx.clean_comp))
              changed|= restore_sym(scores, available_moves_in_comp, get_diag_mirror);
            if(check_sym_antidiag(ctx.clean_comp))
              changed|= restore_sym(scores, available_moves_in_comp, get_antidiag_mirror);
          }
        }
      }
    }
  }
private:
  // --- 角落局部對稱邏輯 ---
  static void filter_corner(edge_t moves, edge_t& rm_mask) {
    auto prune= [&](int e_h, int e_v) {
      if(game_logic::test_bit(moves, e_h) && game_logic::test_bit(moves, e_v)) {
        game_logic::set_bit(rm_mask, e_v);
      }
    };
    prune(0, NUM_H_EDGES);                                                 // Top-Left
    prune(BOARD_W - 1, NUM_H_EDGES + BOARD_W);                             // Top-Right
    prune(BOARD_H * BOARD_W, NUM_H_EDGES + (BOARD_H - 1) * (BOARD_W + 1)); // Bottom-Left
    prune(BOARD_H * BOARD_W + BOARD_W - 1,
        NUM_H_EDGES + BOARD_H * (BOARD_W + 1) - 1); // Bottom-Right
  }
  static bool restore_corner(std::vector<int>& scores, edge_t original_moves) {
    bool changed= false;
    auto rest= [&](int e_h, int e_v) {
      if(game_logic::test_bit(original_moves, e_h) &&
          game_logic::test_bit(original_moves, e_v)) {
        if(scores[e_h] != -INF && scores[e_v] == -INF) {
          scores[e_v]= scores[e_h];
          changed= true;
        } else if(scores[e_v] != -INF && scores[e_h] == -INF) {
          scores[e_h]= scores[e_v];
          changed= true;
        }
      }
    };
    rest(0, NUM_H_EDGES);
    rest(BOARD_W - 1, NUM_H_EDGES + BOARD_W);
    rest(BOARD_H * BOARD_W, NUM_H_EDGES + (BOARD_H - 1) * (BOARD_W + 1));
    rest(BOARD_H * BOARD_W + BOARD_W - 1, NUM_H_EDGES + BOARD_H * (BOARD_W + 1) - 1);
    return changed;
  }
  // --- 幾何對稱檢查邏輯 ---
  template<typename Mirror_func>
  static bool check_sym(edge_t mask, Mirror_func mirror_fn) {
    edge_t temp= mask;
    while(temp) {
      int e= game_logic::pop_lsb(temp);
      if(!game_logic::test_bit(mask, mirror_fn(e))) { return false; }
    }
    return true;
  }
  static bool check_sym_hor(edge_t mask) { return check_sym(mask, get_hor_mirror); }
  static bool check_sym_ver(edge_t mask) { return check_sym(mask, get_ver_mirror); }
  static bool check_sym_diag(edge_t mask) { return check_sym(mask, get_diag_mirror); }
  static bool check_sym_antidiag(edge_t mask) {
    return check_sym(mask, get_antidiag_mirror);
  }
  // --- 幾何過濾標記邏輯 ---
  template<typename Mirror_func>
  static void filter_sym(edge_t moves, edge_t& rm_mask, Mirror_func mirror_fn) {
    edge_t temp= moves;
    while(temp) {
      int move= game_logic::pop_lsb(temp);
      if(game_logic::test_bit(rm_mask, move)) continue;
      int mirrored= mirror_fn(move);
      if(move != mirrored) { game_logic::set_bit(rm_mask, std::max(move, mirrored)); }
    }
  }
  // --- 幾何分數還原邏輯 (改為針對單一子棋局的局部邊) ---
  template<typename Mirror_func>
  static bool restore_sym(
      std::vector<int>& scores, edge_t moves_in_comp, Mirror_func mirror_fn) {
    bool changed= false;
    edge_t temp= moves_in_comp;
    while(temp) {
      int i= game_logic::pop_lsb(temp);
      int mirror= mirror_fn(i);
      if(scores[i] == -INF && scores[mirror] != -INF) {
        scores[i]= scores[mirror];
        changed= true;
      } else if(scores[mirror] == -INF && scores[i] != -INF) {
        scores[mirror]= scores[i];
        changed= true;
      }
    }
    return changed;
  }
  // --- 幾何鏡像轉換函數 ---
  static inline int get_hor_mirror(int edge) {
    if(edge < NUM_H_EDGES) {
      int r= edge / BOARD_W;
      int c= edge % BOARD_W;
      return r * BOARD_W + (BOARD_W - 1 - c);
    } else {
      int v_idx= edge - NUM_H_EDGES;
      int r= v_idx / (BOARD_W + 1);
      int c= v_idx % (BOARD_W + 1);
      return NUM_H_EDGES + r * (BOARD_W + 1) + (BOARD_W - c);
    }
  }
  static inline int get_ver_mirror(int edge) {
    if(edge < NUM_H_EDGES) {
      int r= edge / BOARD_W;
      int c= edge % BOARD_W;
      return (BOARD_H - r) * BOARD_W + c;
    } else {
      int v_idx= edge - NUM_H_EDGES;
      int r= v_idx / (BOARD_W + 1);
      int c= v_idx % (BOARD_W + 1);
      return NUM_H_EDGES + (BOARD_H - 1 - r) * (BOARD_W + 1) + c;
    }
  }
  static inline int get_diag_mirror(int edge) {
    if(edge < NUM_H_EDGES) {
      int r= edge / BOARD_W;
      int c= edge % BOARD_W;
      return NUM_H_EDGES + c * (BOARD_W + 1) + r;
    } else {
      int v_idx= edge - NUM_H_EDGES;
      int r= v_idx / (BOARD_W + 1);
      int c= v_idx % (BOARD_W + 1);
      return c * BOARD_W + r;
    }
  }
  static inline int get_antidiag_mirror(int edge) {
    if(edge < NUM_H_EDGES) {
      int r= edge / BOARD_W;
      int c= edge % BOARD_W;
      int new_r= BOARD_W - 1 - c;
      int new_c= BOARD_W - r;
      return NUM_H_EDGES + new_r * (BOARD_W + 1) + new_c;
    } else {
      int v_idx= edge - NUM_H_EDGES;
      int r= v_idx / (BOARD_W + 1);
      int c= v_idx % (BOARD_W + 1);
      int new_r= BOARD_W - c;
      int new_c= BOARD_W - 1 - r;
      return new_r * BOARD_W + new_c;
    }
  }
};
