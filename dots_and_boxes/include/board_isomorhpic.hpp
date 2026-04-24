#pragma once
#include "ai/ai_global.hpp"
#include "game.hpp"
#include <algorithm>
#include <bitset>
#include <vector>
/* Isomorphic check on single board.
 * 利用 rm (remove) 陣列標記可以被剪裁掉的等價冗餘步。
 */
class Board_isomorphic {
public:
  // ==========================================
  // 唯一對外公開的乾淨 API
  // 外部呼叫: Board_isomorphic::filter_moves(state, moves);
  // ==========================================
  static void filter_moves(const Game_state& st, std::vector<int>& moves) {
    if(moves.empty()) return;
    // 在 Stack 上宣告，極速配置，取代 new vector
    std::vector<bool> rm(NUM_EDGES, false);
    // 依序執行所有對稱檢查 (只做標記，不搬移記憶體)
    corner(st, rm);
    hor(st, moves, rm);
    ver(st, moves, rm);
    diagonal(st, moves, rm);     // 主對角線 (左上 - 右下)
    antidiagonal(st, moves, rm); // 副對角線 (右上 - 左下)
    // 雙指標 In-place 壓縮法 (極致效能的 O(N) 刪除)
    // 將沒被標記刪除的元素往前覆蓋，最後砍掉尾巴
    int insert_idx= 0;
    for(size_t i= 0; i < moves.size(); ++i) {
      if(!rm[moves[i]]) {
        moves[insert_idx++]= moves[i]; // 往前搬移
      }
    }
    // 將 vector 縮小到正確尺寸 (此操作不涉及記憶體重新分配)
    moves.resize(insert_idx);
  }
  // ==========================================
  // 還原被對稱性剪枝省略的分數
  // 外部呼叫: Board_isomorphic::restore(root_state, result);
  // ==========================================
  static void restore(const Game_state& st, Search_result& result) {
    auto& scores= result.all_move_scores;
    bool changed= true;
    // 不斷擴散分數，直到沒有任何 -INF 的邊能被更新為止
    while(changed) {
      changed= false;
      // 1. 還原局部 Corner 對稱 (只有當兩條邊都是空的時候才互通)
      auto restore_corner= [&](int e1, int e2) {
        if(!st.edges[e1] && !st.edges[e2]) {
          if(scores[e1] == -INF && scores[e2] != -INF) {
            scores[e1]= scores[e2];
            changed= true;
          } else if(scores[e2] == -INF && scores[e1] != -INF) {
            scores[e2]= scores[e1];
            changed= true;
          }
        }
      };
      restore_corner(0, NUM_H_EDGES);                     // Top-Left
      restore_corner(BOARD_W - 1, NUM_H_EDGES + BOARD_W); // Top-Right
      restore_corner(
          BOARD_H * BOARD_W, NUM_H_EDGES + (BOARD_H - 1) * (BOARD_W + 1)); // Bottom-Left
      restore_corner(BOARD_H * BOARD_W + BOARD_W - 1,
          NUM_H_EDGES + BOARD_H * (BOARD_W + 1) - 1); // Bottom-Right
      // 2. 還原水平對稱 (Left-Right)
      if(is_hor_symmetric(st)) {
        for(int i= 0; i < NUM_EDGES; ++i) {
          int mirror= get_hor_mirror(i);
          if(scores[i] == -INF && scores[mirror] != -INF) {
            scores[i]= scores[mirror];
            changed= true;
          }
        }
      }
      // 3. 還原垂直對稱 (Top-Bottom)
      if(is_ver_symmetric(st)) {
        for(int i= 0; i < NUM_EDGES; ++i) {
          int mirror= get_ver_mirror(i);
          if(scores[i] == -INF && scores[mirror] != -INF) {
            scores[i]= scores[mirror];
            changed= true;
          }
        }
      }
      // 4. 正方形專用的對角線還原
      if constexpr(BOARD_W == BOARD_H) {
        // 主對角線
        if(is_diag_symmetric(st)) {
          for(int i= 0; i < NUM_EDGES; ++i) {
            int mirror= get_diag_mirror(i);
            if(scores[i] == -INF && scores[mirror] != -INF) {
              scores[i]= scores[mirror];
              changed= true;
            }
          }
        }
        // 副對角線
        if(is_antidiag_symmetric(st)) {
          for(int i= 0; i < NUM_EDGES; ++i) {
            int mirror= get_antidiag_mirror(i);
            if(scores[i] == -INF && scores[mirror] != -INF) {
              scores[i]= scores[mirror];
              changed= true;
            }
          }
        }
      }
    }
  }
private:
  static void corner(const Game_state& st, std::vector<bool>& rm) {
    int tl_h= 0, tl_v= NUM_H_EDGES;
    if(!st.edges[tl_h] && !st.edges[tl_v]) rm[tl_v]= true;
    int tr_h= BOARD_W - 1, tr_v= NUM_H_EDGES + BOARD_W;
    if(!st.edges[tr_h] && !st.edges[tr_v]) rm[tr_v]= true;
    int bl_h= BOARD_H * BOARD_W, bl_v= NUM_H_EDGES + (BOARD_H - 1) * (BOARD_W + 1);
    if(!st.edges[bl_h] && !st.edges[bl_v]) rm[bl_v]= true;
    int br_h= BOARD_H * BOARD_W + BOARD_W - 1,
        br_v= NUM_H_EDGES + BOARD_H * (BOARD_W + 1) - 1;
    if(!st.edges[br_h] && !st.edges[br_v]) rm[br_v]= true;
  }
  static void hor(
      const Game_state& st, const std::vector<int>& moves, std::vector<bool>& rm) {
    if(!is_hor_symmetric(st)) return;
    for(int move: moves) {
      if(rm[move]) continue;
      int mirrored= get_hor_mirror(move);
      if(move != mirrored) rm[std::max(move, mirrored)]= true;
    }
  }
  static void ver(
      const Game_state& st, const std::vector<int>& moves, std::vector<bool>& rm) {
    if(!is_ver_symmetric(st)) return;
    for(int move: moves) {
      if(rm[move]) continue;
      int mirrored= get_ver_mirror(move);
      if(move != mirrored) rm[std::max(move, mirrored)]= true;
    }
  }
  static void diagonal(
      const Game_state& st, const std::vector<int>& moves, std::vector<bool>& rm) {
    if constexpr(BOARD_W != BOARD_H) return; // 僅限正方形
    if(!is_diag_symmetric(st)) return;
    for(int move: moves) {
      if(rm[move]) continue;
      int mirrored_move= get_diag_mirror(move);
      if(move != mirrored_move) { rm[std::max(move, mirrored_move)]= true; }
    }
  }
  static void antidiagonal(
      const Game_state& st, const std::vector<int>& moves, std::vector<bool>& rm) {
    if constexpr(BOARD_W != BOARD_H) return; // 僅限正方形
    if(!is_antidiag_symmetric(st)) return;
    for(int move: moves) {
      if(rm[move]) continue;
      int mirrored_move= get_antidiag_mirror(move);
      if(move != mirrored_move) { rm[std::max(move, mirrored_move)]= true; }
    }
  }
private:
  // --- 輔助函式：取得鏡像邊的 Index ---
  static inline int get_hor_mirror(int edge) {
    if(edge < NUM_H_EDGES) { // 橫邊
      int r= edge / BOARD_W;
      int c= edge % BOARD_W;
      return r * BOARD_W + (BOARD_W - 1 - c);
    } else { // 縱邊
      int v_idx= edge - NUM_H_EDGES;
      int r= v_idx / (BOARD_W + 1);
      int c= v_idx % (BOARD_W + 1);
      return NUM_H_EDGES + r * (BOARD_W + 1) + (BOARD_W - c);
    }
  }
  static inline int get_ver_mirror(int edge) {
    if(edge < NUM_H_EDGES) { // 橫邊
      int r= edge / BOARD_W;
      int c= edge % BOARD_W;
      return (BOARD_H - r) * BOARD_W + c;
    } else { // 縱邊
      int v_idx= edge - NUM_H_EDGES;
      int r= v_idx / (BOARD_W + 1);
      int c= v_idx % (BOARD_W + 1);
      return NUM_H_EDGES + (BOARD_H - 1 - r) * (BOARD_W + 1) + c;
    }
  }
  static inline int get_diag_mirror(int edge) {
    if(edge < NUM_H_EDGES) { // 橫邊映到縱邊
      int r= edge / BOARD_W;
      int c= edge % BOARD_W;
      return NUM_H_EDGES + c * (BOARD_W + 1) + r;
    } else { // 縱邊映到橫邊
      int v_idx= edge - NUM_H_EDGES;
      int r= v_idx / (BOARD_W + 1);
      int c= v_idx % (BOARD_W + 1);
      return c * BOARD_W + r;
    }
  }
  // --- 輔助函式：檢查全盤對稱性 ---
  static bool is_hor_symmetric(const Game_state& st) {
    for(size_t i= st.edges._Find_first(); i < NUM_EDGES; i= st.edges._Find_next(i)) {
      if(!st.edges[get_hor_mirror(i)]) return false;
    }
    return true;
  }
  static bool is_ver_symmetric(const Game_state& st) {
    for(size_t i= st.edges._Find_first(); i < NUM_EDGES; i= st.edges._Find_next(i)) {
      if(!st.edges[get_ver_mirror(i)]) return false;
    }
    return true;
  }
  static bool is_diag_symmetric(const Game_state& st) {
    for(size_t i= st.edges._Find_first(); i < NUM_EDGES; i= st.edges._Find_next(i)) {
      if(!st.edges[get_diag_mirror(i)]) return false;
    }
    return true;
  }
  // --- 輔助函式：取得副對角線鏡像邊的 Index ---
  static inline int get_antidiag_mirror(int edge) {
    if(edge < NUM_H_EDGES) {
      // 橫邊映射到縱邊
      int r= edge / BOARD_W;
      int c= edge % BOARD_W;
      int new_r= BOARD_W - 1 - c;
      int new_c= BOARD_W - r;
      return NUM_H_EDGES + new_r * (BOARD_W + 1) + new_c;
    } else {
      // 縱邊映射到橫邊
      int v_idx= edge - NUM_H_EDGES;
      int r= v_idx / (BOARD_W + 1);
      int c= v_idx % (BOARD_W + 1);
      int new_r= BOARD_W - c;
      int new_c= BOARD_W - 1 - r;
      return new_r * BOARD_W + new_c;
    }
  }
  // --- 輔助函式：檢查全盤副對角線對稱性 ---
  static bool is_antidiag_symmetric(const Game_state& st) {
    // 快速防禦：非正方形直接回傳 false
    if constexpr(BOARD_W != BOARD_H) return false;
    for(size_t i= st.edges._Find_first(); i < NUM_EDGES; i= st.edges._Find_next(i)) {
      if(!st.edges[get_antidiag_mirror(i)]) return false;
    }
    return true;
  }
};
;
