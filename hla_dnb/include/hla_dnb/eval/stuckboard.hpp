#pragma once
#include "Fixed_vector.hpp"
#include "Game_state.hpp"
#include <algorithm>
#include <iostream>
#include <string_view>
struct Comp_boxes {
  bool has_boundary_edge= false;
  int num_deg0= 0;
  int num_deg1= 0;
  int num_deg3= 0;
  // 點格棋中，一個子棋局最多涵蓋 NUM_BOXES 個格子
  Fixed_vector<int, NUM_BOXES> comp_boxes;
};
// Order is matter
enum class BOX_TYPE {
  HALF_CLOSED_SHORT_CHAIN= 1,
  CLOSED_SHORT_CHAIN,
  CLOSED_LONG_CHAIN,
  HALF_CLOSED_LONG_CHAIN,
  SHORT_CHAIN_1BOX,
  SHORT_CHAIN_2BOX,
  LOOP,
  LONG_CHAIN,
  NONE
};
constexpr std::string_view to_string(BOX_TYPE type) {
  switch(type) {
  case BOX_TYPE::NONE: return "NONE";
  case BOX_TYPE::SHORT_CHAIN_2BOX: return "SHORT_CHAIN_2BOX";
  case BOX_TYPE::SHORT_CHAIN_1BOX: return "SHORT_CHAIN_1BOX";
  case BOX_TYPE::LONG_CHAIN: return "LONG_CHAIN";
  case BOX_TYPE::LOOP: return "LOOP";
  case BOX_TYPE::HALF_CLOSED_SHORT_CHAIN: return "HALF_CLOSED_SHORT_CHAIN";
  case BOX_TYPE::CLOSED_SHORT_CHAIN: return "CLOSED_SHORT_CHAIN";
  case BOX_TYPE::HALF_CLOSED_LONG_CHAIN: return "HALF_CLOSED_LONG_CHAIN";
  case BOX_TYPE::CLOSED_LONG_CHAIN: return "CLOSED_LONG_CHAIN";
  default: return "UNKNOWN";
  }
}
inline std::ostream& operator<<(std::ostream& os, BOX_TYPE type) {
  return os << to_string(type);
}
struct Macro_chain {
  BOX_TYPE type;
  int len;
};
// 用靜態陣列取代 std::vector<std::vector<int>> 的二維陣列
struct Comp_type {
  Fixed_vector<Fixed_vector<int, NUM_BOXES>, MAX_SUBBOARD> comps;
  Fixed_vector<BOX_TYPE, MAX_SUBBOARD> type;
};
class Stuck_board {
private:
  // --- 編譯期預計算：所有位於邊界的邊 (Boundary Edges Mask) ---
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
  // 將單個 edge_t 子棋局遮罩解析為 Comp_boxes 結構
  static Comp_boxes analyze_component(const Game_state& state, edge_t comp_mask) {
    Comp_boxes cb;
    cb.has_boundary_edge= false;
    // 將 1 (非區塊) 轉為 0，0 (區塊內) 轉為 1，並過濾掉不合法的位元
    edge_t active_edges= (~comp_mask) & game_logic::VALID_EDGES_MASK;
    uint64_t box_mask= 0; // 用於 Box 自動去重 (最多 49 個 Box，uint64_t 絕對夠用)
    while(active_edges) {
      int edge_idx= game_logic::pop_lsb(active_edges);
      // 檢查是否觸碰邊界
      if(game_logic::test_bit(BOUNDARY_EDGES_MASK, edge_idx)) {
        cb.has_boundary_edge= true;
      }
      auto [b1, b2]= game_logic::edge_to_box(edge_idx);
      // 處理相鄰格子的 Lambda
      auto process_box= [&](int b) {
        if(b != -1 && !game_logic::test_bit(box_mask, b)) {
          game_logic::set_bit(box_mask, b);
          cb.comp_boxes.push_back(b);
          int deg= game_logic::get_edge_num(state.edges & game_logic::box_masks[b]);
          if(deg == 3) {
            cb.num_deg3++;
          } else if(deg == 0) {
            cb.num_deg0++;
          } else if(deg == 1) {
            cb.num_deg1++;
          }
        }
      };
      process_box(b1);
      process_box(b2);
    }
    return cb;
  }
public:
  static bool is_stuck_board(const Game_state& st) {
    // 使用 Bitboard 計算每個格子的 Degree
    for(int i= 0; i < NUM_BOXES; ++i) {
      int deg= game_logic::get_edge_num(st.edges & game_logic::box_masks[i]);
      if(deg == 0 || deg == 1) { return false; }
    }
    return true;
  }
  static BOX_TYPE classify_chain(const Comp_boxes& cb) {
    int sz= cb.comp_boxes.size();
    if(cb.num_deg0 > 0 || cb.num_deg1 > 0) { return BOX_TYPE::NONE; }
    if(cb.num_deg3 == 0) {
      if(!cb.has_boundary_edge) { return BOX_TYPE::LOOP; }
      if(sz >= 3) {
        return BOX_TYPE::LONG_CHAIN;
      } else {
        return (sz == 2) ? BOX_TYPE::SHORT_CHAIN_2BOX : BOX_TYPE::SHORT_CHAIN_1BOX;
      }
    } else if(cb.num_deg3 == 1) {
      return (sz >= 2) ? BOX_TYPE::HALF_CLOSED_LONG_CHAIN
                       : BOX_TYPE::HALF_CLOSED_SHORT_CHAIN;
    } else if(cb.num_deg3 == 2) {
      return (sz >= 4) ? BOX_TYPE::CLOSED_LONG_CHAIN : BOX_TYPE::CLOSED_SHORT_CHAIN;
    }
    return BOX_TYPE::NONE;
  }
  // 修改：改為接收與回傳 Fixed_vector
  static std::pair<Comp_type, Fixed_vector<Macro_chain, MAX_SUBBOARD>>
  extract_macro_chains(
      const Game_state& state, const Fixed_vector<edge_t, MAX_SUBBOARD>& comps) {
    Comp_type ct;
    Fixed_vector<Macro_chain, MAX_SUBBOARD> chains;
    for(size_t i= 0; i < comps.size(); ++i) {
      // 透過遮罩解析出 Comp_boxes
      Comp_boxes cb= analyze_component(state, comps[i]);
      auto type= classify_chain(cb);
      // stuff into return
      chains.push_back({ type, static_cast<int>(cb.comp_boxes.size()) });
      ct.type.push_back(type);
      // Fixed_vector 不支援 std::move，直接賦值拷貝即可（體積極小，速度極快）
      ct.comps.push_back(cb.comp_boxes);
    }
    return { ct, chains }; // 回傳拷貝，因 RVO 會直接建構在外部 Stack
  }
  static int solve_stuck_board_macro2(Fixed_vector<Macro_chain, MAX_SUBBOARD>& chains) {
    std::sort(chains.begin(), chains.end(),
        [](const Macro_chain& a, const Macro_chain& b) { return a.type > b.type; });
    int score= 0;
    int last_idx= chains.size() - 1;
    // free score
    while(last_idx >= 0 && (chains[last_idx].type == BOX_TYPE::HALF_CLOSED_SHORT_CHAIN ||
                               chains[last_idx].type == BOX_TYPE::CLOSED_SHORT_CHAIN)) {
      score+= chains[last_idx].len;
      last_idx--;
    }
    // count num
    int closed_long_chain_num= 0;
    for(int i= 0; i <= last_idx; ++i) {
      if(chains[i].type == BOX_TYPE::HALF_CLOSED_LONG_CHAIN ||
          chains[i].type == BOX_TYPE::CLOSED_LONG_CHAIN) {
        closed_long_chain_num++;
      }
    }
    // free score
    while(closed_long_chain_num > 1) {
      score+= chains[last_idx].len;
      last_idx--;
      closed_long_chain_num--;
    }
    score+= solve_stuck_board_macro2_rec(chains, last_idx);
    return score;
  }
  static int solve_stuck_board_macro2_rec(
      const Fixed_vector<Macro_chain, MAX_SUBBOARD>& chains, int end_idx) {
    if(end_idx < 0) return 0;
    auto type= chains[end_idx].type;
    auto box= chains[end_idx].len;
    int sacrifice= 2;
    if(type == BOX_TYPE::CLOSED_LONG_CHAIN || type == BOX_TYPE::LOOP) { sacrifice= 4; }
    int takeall= box;
    int doublecross= box - 2 * sacrifice;
    int remain= solve_stuck_board_macro2_rec(chains, end_idx - 1);
    if(type == BOX_TYPE::CLOSED_LONG_CHAIN || type == BOX_TYPE::HALF_CLOSED_LONG_CHAIN) {
      return std::max(takeall + remain, doublecross - remain);
    } else if(type == BOX_TYPE::SHORT_CHAIN_1BOX || type == BOX_TYPE::SHORT_CHAIN_2BOX) {
      return -takeall - remain;
    } else if(type == BOX_TYPE::LOOP) {
      if(end_idx == 0) return -takeall;
      return std::min(-takeall - remain, -doublecross + remain);
    } else if(type == BOX_TYPE::LONG_CHAIN) {
      if(end_idx == 0) return -takeall;
      return std::min(-takeall - remain, -doublecross + remain);
    }
    return 0;
  }
  // Bitboard 剪枝
  // If return true, then has best move
  static bool stuck_board_prune(
      const Game_state& state, Comp_type& comp_type, edge_t& moves) {
    // 取得某個 Box 的所有空邊 (Bitboard)
    auto get_empty_edges_from_box= [](const Game_state& st, int box_idx) -> edge_t {
      return (~st.edges) & game_logic::box_masks[box_idx];
    };
    Fixed_vector<size_t, MAX_SUBBOARD> indices;
    for(size_t i= 0; i < comp_type.comps.size(); ++i) { indices.push_back(i); }
    std::sort(indices.begin(), indices.end(), [&](size_t a, size_t b) {
      auto get_priority= [&](size_t idx) {
        BOX_TYPE t= comp_type.type[idx];
        // 越小越優先
        if(t == BOX_TYPE::CLOSED_SHORT_CHAIN || t == BOX_TYPE::HALF_CLOSED_SHORT_CHAIN)
          return 10;
        if(t == BOX_TYPE::CLOSED_LONG_CHAIN) return 20;
        if(t == BOX_TYPE::HALF_CLOSED_LONG_CHAIN) return 30;
        if(t == BOX_TYPE::SHORT_CHAIN_2BOX) return 40;
        if(t == BOX_TYPE::SHORT_CHAIN_1BOX) { return 45; }
        if(t == BOX_TYPE::LOOP || t == BOX_TYPE::LONG_CHAIN) return 50;
        return 60;
      };
      int p_a= get_priority(a);
      int p_b= get_priority(b);
      // 【關鍵修正】當優先級相同時，強制依照索引值大小排序 (Tie-breaker)
      if(p_a != p_b) return p_a < p_b;
      return a < b;
    });
    for(size_t i= 0; i < indices.size(); ++i) {
      size_t idx= indices[i];
      const auto& cb= comp_type.comps[idx];
      auto type= comp_type.type[idx];
      // 不處理 Stuckboard 子棋局的例外
      if(type == BOX_TYPE::NONE) {
        continue;
      }
      // 免費分數，挑一個走人
      else if(type == BOX_TYPE::CLOSED_SHORT_CHAIN ||
              type == BOX_TYPE::HALF_CLOSED_SHORT_CHAIN) {
        edge_t empty_edges= get_empty_edges_from_box(state, cb[0]);
        int forced_edge= game_logic::pop_lsb(empty_edges);
        moves= 0;
        game_logic::set_bit(moves, forced_edge); // 強制只走這一步
        return true;
      }
      // 如果夠長，就有免費分數，挑一個走人
      else if(type == BOX_TYPE::CLOSED_LONG_CHAIN) {
        if(cb.size() > 4) {
          for(auto box_idx: cb) {
            // 找到得分點，並強制走那一步
            if(game_logic::get_edge_num(state.edges & game_logic::box_masks[box_idx]) ==
                3) {
              edge_t empty_edges= get_empty_edges_from_box(state, box_idx);
              int forced_edge= game_logic::pop_lsb(empty_edges);
              moves= 0;
              game_logic::set_bit(moves, forced_edge);
              return true;
            }
          }
        }
        // 三個邊移除一個，剩中間和旁邊
        else {
          for(auto box_idx: cb) {
            if(game_logic::get_edge_num(state.edges & game_logic::box_masks[box_idx]) ==
                3) {
              edge_t empty_edges= get_empty_edges_from_box(state, box_idx);
              moves&= ~empty_edges;
              continue;
            }
          }
        }
      }
      // 如果夠長，就有免費分數，挑一個走人
      else if(type == BOX_TYPE::HALF_CLOSED_LONG_CHAIN) {
        if(cb.size() > 2) {
          for(auto box_idx: cb) {
            // 找到得分點，並強制走那一步
            if(game_logic::get_edge_num(state.edges & game_logic::box_masks[box_idx]) ==
                3) {
              edge_t empty_edges= get_empty_edges_from_box(state, box_idx);
              int forced_edge= game_logic::pop_lsb(empty_edges);
              moves= 0;
              game_logic::set_bit(moves, forced_edge);
              return true;
            }
          }
        }
      } else if(type == BOX_TYPE::SHORT_CHAIN_2BOX) {
        bool has_shortchain1box= false;
        for(auto t: comp_type.type) {
          if(t == BOX_TYPE::SHORT_CHAIN_1BOX) {
            has_shortchain1box= true;
            break;
          }
        }
        edge_t empty1= get_empty_edges_from_box(state, cb[0]);
        edge_t empty2= get_empty_edges_from_box(state, cb[1]);
        edge_t combined= empty1 | empty2;
        // 優先下 short chain 1 box, 全部移掉
        if(has_shortchain1box) {
          moves&= ~combined;
          continue;
        }
        // 移除邊界邊
        edge_t to_remove= combined & BOUNDARY_EDGES_MASK;
        moves&= ~to_remove;
        continue;
      }
      // 全部移除
      else if(type == BOX_TYPE::LOOP || type == BOX_TYPE::LONG_CHAIN) {
        edge_t to_remove= 0;
        for(auto box_idx: cb) { to_remove|= get_empty_edges_from_box(state, box_idx); }
        moves&= ~to_remove;
        continue;
      }
    }
    return false;
  }
};
