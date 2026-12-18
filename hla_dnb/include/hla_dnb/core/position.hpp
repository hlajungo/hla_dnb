#pragma once
#include "hla_dnb/core/board_config.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <iostream>
#include <string>
#include <utility>
namespace hla_dnb::core {
#if HLA_DNB_BOARD_W <= 5 && HLA_DNB_BOARD_H <= 5
using edge_t= uint64_t;         // 60 edge < 64
using relative_score_t= int8_t; // 25 box < 64
#elif HLA_DNB_BOARD_W <= 7 && HLA_DNB_BOARD_H <= 7
using edge_t= unsigned __int128; // 112 edge < 128
using relative_score_t= int8_t;  // 49 box < 64
#endif
constexpr int NUM_BOXES= BOARD_W * BOARD_H;
constexpr int NUM_H_EDGES= (BOARD_H + 1) * BOARD_W;
constexpr int NUM_V_EDGES= BOARD_H * (BOARD_W + 1);
constexpr int NUM_EDGES= NUM_H_EDGES + NUM_V_EDGES;
constexpr int MAX_SUBBOARD= []() constexpr {
  int total_boxes= BOARD_W * BOARD_H;
  int boundary_boxes=
      (BOARD_W <= 2 || BOARD_H <= 2) ? total_boxes : (2 * BOARD_W + 2 * BOARD_H - 4);
  int inside_boxes= total_boxes - boundary_boxes;
  // 最大子棋局數量是一個處於邊界的箱子組成子棋局，加上至少兩個不處於邊界的箱子組成一個子棋局。
  // 算法基於貪婪思想，沒有數學證實。
  return boundary_boxes + (inside_boxes / 2);
}();
constexpr edge_t VALID_EDGES_MASK=
    (NUM_EDGES == sizeof(edge_t) * 8) ? ~(edge_t)0 : (((edge_t)1 << NUM_EDGES) - 1);
constexpr std::array<edge_t, NUM_BOXES> BOX_MASKS= []() {
  std::array<edge_t, NUM_BOXES> arr{};
  for(int r= 0; r < BOARD_H; ++r) {
    for(int c= 0; c < BOARD_W; ++c) {
      int top= r * BOARD_W + c;
      int bottom= (r + 1) * BOARD_W + c;
      int left= NUM_H_EDGES + r * (BOARD_W + 1) + c;
      int right= NUM_H_EDGES + r * (BOARD_W + 1) + (c + 1);
      arr[r * BOARD_W + c]= ((edge_t)1 << top) | ((edge_t)1 << bottom) |
                            ((edge_t)1 << left) | ((edge_t)1 << right);
    }
  }
  return arr;
}();
static constexpr edge_t BOUNDARY_EDGES_MASK= []() {
  edge_t mask= 0;
  for(int i= 0; i < NUM_EDGES; ++i) {
    if(i < NUM_H_EDGES) {
      if(i < BOARD_W || i >= BOARD_H * BOARD_W) mask|= ((edge_t)1 << i);
    } else {
      int v_edge= i - NUM_H_EDGES;
      int col= v_edge % (BOARD_W + 1);
      if(col == 0 || col == BOARD_W) mask|= ((edge_t)1 << i);
    }
  }
  return mask;
}();
struct Move {
  bool is_vertical;
  int r, c;
  std::string to_str() const {
    return (is_vertical ? "V(" : "H(") + std::to_string(r) + "," + std::to_string(c) +
           ")";
  }
};
struct Position {
  /*
   * example of 3x3 encoding in variable `edges`:
   *  .  0  .  1  .  2  .
   * 12  B 13  B 14  B 15
   *  .  3  .  4  .  5  .
   * 16  B 17  B 18  B 19
   *  .  6  .  7  .  8  .
   * 20  B 21  B 22  B 23
   *  .  9  . 10  . 11  .
   **/
  edge_t edges= 0;
  // P1 - P2 的分數
  relative_score_t relative_score= 0;
  // 0 = P1, 1 = P2.
  bool current_player= 0;
  // -----------------------------------------------------
  // 靜態工具函式 (純位元操作與索引轉換)
  // -----------------------------------------------------
  template<typename T> static constexpr void set_bit(T& bitboard, int idx) {
    bitboard|= ((T)1 << idx);
  }
  template<typename T> static constexpr bool test_bit(const T& bitboard, int idx) {
    return (bitboard & ((T)1 << idx)) != 0;
  }
  template<typename T> static constexpr void clear_bit(T& bitboard, int idx) {
    bitboard&= ~((T)1 << idx);
  }
  static constexpr int hor_idx(int r, int c) { return r * BOARD_W + c; }
  static constexpr int ver_idx(int r, int c) {
    return NUM_H_EDGES + r * (BOARD_W + 1) + c;
  }
  static int get_edge_num(edge_t e) {
    int count= 0;
    while(e) {
      e&= (e - 1);
      count++;
    }
    return count;
  }
  static int get_empty_edge_num(edge_t e) { return NUM_EDGES - get_edge_num(e); }
  static inline int popcount(edge_t e) {
    if constexpr(sizeof(edge_t) <= 8) {
      return std::popcount(static_cast<uint64_t>(e));
    } else {
      return std::popcount(static_cast<uint64_t>(e)) +
             std::popcount(static_cast<uint64_t>(e >> 64));
    }
  }
  template<typename T> static inline int pop_lsb(T& mask) {
    if constexpr(sizeof(T) <= 8) {
      int idx= __builtin_ctzll(static_cast<uint64_t>(mask));
      mask&= mask - 1;
      return idx;
    } else {
      uint64_t low= static_cast<uint64_t>(mask);
      if(low) {
        int idx= __builtin_ctzll(low);
        mask&= mask - 1;
        return idx;
      } else {
        int idx= __builtin_ctzll(static_cast<uint64_t>(mask >> 64)) + 64;
        mask&= mask - 1;
        return idx;
      }
    }
  }
  static Move edge_to_move(int idx) {
    Move m;
    if(idx < NUM_H_EDGES) {
      m.is_vertical= false;
      m.r= idx / BOARD_W;
      m.c= idx % BOARD_W;
    } else {
      m.is_vertical= true;
      int v= idx - NUM_H_EDGES;
      m.r= v / (BOARD_W + 1);
      m.c= v % (BOARD_W + 1);
    }
    return m;
  }
  static int move_to_edge(int r, int c, bool is_vertical) {
    return is_vertical ? (NUM_H_EDGES + r * (BOARD_W + 1) + c) : (r * BOARD_W + c);
  }
  static int move_to_edge(const Move& m) { return move_to_edge(m.r, m.c, m.is_vertical); }
  static std::pair<int, int> edge_to_box(int edge) {
    int box1= -1;
    int box2= -1;
    if(edge < NUM_H_EDGES) {
      int r= edge / BOARD_W;
      int c= edge % BOARD_W;
      if(r > 0) box1= (r - 1) * BOARD_W + c;
      if(r < BOARD_H) box2= r * BOARD_W + c;
    } else {
      int v_idx= edge - NUM_H_EDGES;
      int r= v_idx / (BOARD_W + 1);
      int c= v_idx % (BOARD_W + 1);
      if(c > 0) box1= r * BOARD_W + (c - 1);
      if(c < BOARD_W) box2= r * BOARD_W + c;
    }
    return { box1, box2 };
  }
  // -----------------------------------------------------
  // 成員函式 (綁定實體狀態的行為)
  // -----------------------------------------------------
  inline edge_t get_legal_moves() const { return (~edges) & VALID_EDGES_MASK; }
  inline bool is_terminal() const { return edges == VALID_EDGES_MASK; }
  inline int check_box(int box_idx) const {
    return ((edges & BOX_MASKS[box_idx]) == BOX_MASKS[box_idx]) ? 1 : 0;
  }
  inline int make_move(int edge_idx) {
    set_bit(edges, edge_idx);
    int points_gained= 0;
    if(edge_idx < NUM_H_EDGES) {
      int r= edge_idx / BOARD_W;
      int c= edge_idx % BOARD_W;
      if(r > 0) points_gained+= check_box((r - 1) * BOARD_W + c);
      if(r < BOARD_H) points_gained+= check_box(r * BOARD_W + c);
    } else {
      int v_idx= edge_idx - NUM_H_EDGES;
      int r= v_idx / (BOARD_W + 1);
      int c= v_idx % (BOARD_W + 1);
      if(c > 0) points_gained+= check_box(r * BOARD_W + (c - 1));
      if(c < BOARD_W) points_gained+= check_box(r * BOARD_W + c);
    }
    if(current_player == 0)
      relative_score+= points_gained;
    else
      relative_score-= points_gained;
    if(points_gained == 0) current_player= !current_player;
    return points_gained;
  }
  inline bool try_make_move(int edge_idx, bool& is_gained_box) {
    if(edge_idx >= NUM_EDGES) return false;
    if(test_bit(edges, edge_idx)) return false;
    is_gained_box= (make_move(edge_idx) > 0);
    return true;
  }
  inline int get_winner() const {
    if(relative_score > 0) return 1;
    if(relative_score < 0) return 2;
    return 0;
  }
  inline int get_degree_2_boxes() const {
    int count= 0;
    for(int i= 0; i < NUM_BOXES; ++i) {
      edge_t current_box_edges= edges & BOX_MASKS[i];
      count+= (get_edge_num(current_box_edges) == 2);
    }
    return count;
  }
  inline void set_hor_edge_row(int r) {
    for(int c= 0; c < BOARD_W; ++c) set_bit(edges, move_to_edge(r, c, false));
  }
  inline void set_hor_edge_col(int c) {
    for(int r= 0; r <= BOARD_H; ++r) set_bit(edges, move_to_edge(r, c, false));
  }
  inline void set_ver_edge_row(int r) {
    for(int c= 0; c <= BOARD_W; ++c) set_bit(edges, move_to_edge(r, c, true));
  }
  inline void set_ver_edge_col(int c) {
    for(int r= 0; r < BOARD_H; ++r) set_bit(edges, move_to_edge(r, c, true));
  }
  void print_board() const {
    edge_t boxes_captured= 0;
    int total_captured= 0;
    for(int i= 0; i < NUM_BOXES; ++i) {
      if((edges & BOX_MASKS[i]) == BOX_MASKS[i]) {
        set_bit(boxes_captured, i);
        total_captured++;
      }
    }
    int p1_score= (total_captured + relative_score) / 2;
    int p2_score= (total_captured - relative_score) / 2;
    std::cout << "\n   ";
    for(int c= 0; c <= BOARD_W; ++c) std::cout << c << "   ";
    std::cout << "\n";
    for(int r= 0; r <= BOARD_H; ++r) {
      std::cout << r << "  ";
      for(int c= 0; c < BOARD_W; ++c) {
        std::cout << "+";
        int h_idx= r * BOARD_W + c;
        if(test_bit(edges, h_idx))
          std::cout << "---";
        else
          std::cout << "   ";
      }
      std::cout << "+\n";
      if(r < BOARD_H) {
        std::cout << "   ";
        for(int c= 0; c <= BOARD_W; ++c) {
          int v_idx= NUM_H_EDGES + r * (BOARD_W + 1) + c;
          if(test_bit(edges, v_idx))
            std::cout << "|";
          else
            std::cout << " ";
          if(c < BOARD_W) {
            int box_idx= r * BOARD_W + c;
            if(test_bit(boxes_captured, box_idx))
              std::cout << " X ";
            else
              std::cout << "   ";
          }
        }
        std::cout << "\n";
      }
    }
    std::cout << "Score -> P1: " << p1_score << " | P2: " << p2_score << "\n";
    std::cout << "Current Player: " << (current_player == 0 ? "P1" : "P2") << "\n";
    std::cout << "--------------------------------------\n";
  }
};
} // namespace hla_dnb::core
