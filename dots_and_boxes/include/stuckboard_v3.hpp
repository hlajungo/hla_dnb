#pragma once
#include "game.hpp"
#include <algorithm>
#include <iostream>
#include <string_view>
#include <vector>
struct Comp_boxes_v3 {
  bool has_boundary_edge;
  int num_deg0= 0;
  int num_deg1= 0;
  int num_deg3= 0;
  std::vector<int> comp_boxes;
};
enum class BOX_TYPE_V3 {
  HALF_CLOSED_SHORT_CHAIN= 1,
  CLOSED_SHORT_CHAIN,
  CLOSED_LONG_CHAIN, // 送 4 分，先手優先消耗
  HALF_CLOSED_LONG_CHAIN,
  SHORT_CHAIN_1BOX,
  SHORT_CHAIN_2BOX,
  LOOP, // 送 4 分，先手優先選擇
  LONG_CHAIN,
  NONE
};
constexpr std::string_view to_string(BOX_TYPE_V3 type) {
  switch(type) {
  case BOX_TYPE_V3::NONE: return "NONE";
  case BOX_TYPE_V3::SHORT_CHAIN_2BOX: return "SHORT_CHAIN_2BOX";
  case BOX_TYPE_V3::SHORT_CHAIN_1BOX: return "SHORT_CHAIN_1BOX";
  case BOX_TYPE_V3::LONG_CHAIN: return "LONG_CHAIN";
  case BOX_TYPE_V3::LOOP: return "LOOP";
  case BOX_TYPE_V3::HALF_CLOSED_SHORT_CHAIN: return "HALF_CLOSED_SHORT_CHAIN";
  case BOX_TYPE_V3::CLOSED_SHORT_CHAIN: return "CLOSED_SHORT_CHAIN";
  case BOX_TYPE_V3::HALF_CLOSED_LONG_CHAIN: return "HALF_CLOSED_LONG_CHAIN";
  case BOX_TYPE_V3::CLOSED_LONG_CHAIN: return "CLOSED_LONG_CHAIN";
  default: return "UNKNOWN";
  }
}
inline std::ostream& operator<<(std::ostream& os, BOX_TYPE_V3 type) {
  return os << to_string(type);
}
// 用於宏觀狀態機的結構體
struct Macro_chain {
  BOX_TYPE_V3 type;
  int len;
};
struct Comp_type {
  std::vector<std::vector<int>> comps;
  std::vector<BOX_TYPE_V3> type;
};
class Stuck_board_v3 {
public:
  static bool is_stuck_board(const Game_state& st) {
    for(auto deg: st.box_degrees) {
      if(deg == 0 || deg == 1) { return false; }
    }
    return true;
  }
  inline static bool is_boundary_edge(int edge) {
    if(edge < NUM_H_EDGES) {
      if(edge < BOARD_W) { return true; }
      if(edge >= BOARD_H * BOARD_W) { return true; }
    } else {
      int v_edge= edge - NUM_H_EDGES;
      int col= v_edge % (BOARD_W + 1);
      if(col == 0 || col == BOARD_W) { return true; }
    }
    return false;
  }
  static std::vector<Comp_boxes_v3> get_all_components(
      const Game_state& state, const std::vector<int>& moves) {
    std::vector<Comp_boxes_v3> result;
    if(moves.empty()) return result;
    int adj[NUM_EDGES][8];
    int adj_len[NUM_EDGES]= { 0 };
    for(int b= 0; b < NUM_BOXES; ++b) {
      if(state.box_degrees[b] == 4) continue;
      auto [t, bot, l, r]= Game_logic::box2edge[b];
      int edges[4];
      int e_cnt= 0;
      if(!state.edges[t]) edges[e_cnt++]= t;
      if(!state.edges[bot]) edges[e_cnt++]= bot;
      if(!state.edges[l]) edges[e_cnt++]= l;
      if(!state.edges[r]) edges[e_cnt++]= r;
      for(int i= 0; i < e_cnt; ++i) {
        for(int j= 0; j < e_cnt; ++j) {
          if(i != j) { adj[edges[i]][adj_len[edges[i]]++]= edges[j]; }
        }
      }
    }
    bool visited[NUM_EDGES]= { false };
    int q[NUM_EDGES];
    int box_buffer[NUM_EDGES * 2];
    for(int start_edge: moves) {
      if(visited[start_edge]) continue;
      int head= 0, tail= 0;
      q[tail++]= start_edge;
      visited[start_edge]= true;
      bool has_boundary= false;
      int box_cnt= 0;
      while(head < tail) {
        int curr= q[head++];
        if(is_boundary_edge(curr)) has_boundary= true;
        auto [b1, b2]= Game_logic::edge_to_box(curr);
        if(b1 != -1) box_buffer[box_cnt++]= b1;
        if(b2 != -1) box_buffer[box_cnt++]= b2;
        for(int i= 0; i < adj_len[curr]; ++i) {
          int neighbor= adj[curr][i];
          if(!visited[neighbor]) {
            visited[neighbor]= true;
            q[tail++]= neighbor;
          }
        }
      }
      if(box_cnt > 0) {
        std::sort(box_buffer, box_buffer + box_cnt);
        int unique_cnt= std::unique(box_buffer, box_buffer + box_cnt) - box_buffer;
        Comp_boxes_v3 cb;
        cb.has_boundary_edge= has_boundary;
        cb.comp_boxes.assign(box_buffer, box_buffer + unique_cnt);
        for(int b: cb.comp_boxes) {
          if((int)state.box_degrees[b] == 3) { cb.num_deg3++; }
          if((int)state.box_degrees[b] == 0) { cb.num_deg0++; }
          if((int)state.box_degrees[b] == 1) { cb.num_deg1++; }
        }
        result.push_back(std::move(cb));
      }
    }
    return result;
  }
  static BOX_TYPE_V3 classify_chain(const Comp_boxes_v3& cb) {
    int sz= cb.comp_boxes.size();
    if(cb.num_deg0 > 0 || cb.num_deg1 > 0) { return BOX_TYPE_V3::NONE; }
    if(cb.num_deg3 == 0) {
      if(!cb.has_boundary_edge) { return BOX_TYPE_V3::LOOP; }
      if(sz >= 3) {
        return BOX_TYPE_V3::LONG_CHAIN;
      } else {
        return (sz == 2) ? BOX_TYPE_V3::SHORT_CHAIN_2BOX : BOX_TYPE_V3::SHORT_CHAIN_1BOX;
      }
    } else if(cb.num_deg3 == 1) {
      return (sz >= 2) ? BOX_TYPE_V3::HALF_CLOSED_LONG_CHAIN
                       : BOX_TYPE_V3::HALF_CLOSED_SHORT_CHAIN;
    } else if(cb.num_deg3 == 2) {
      return (sz >= 4) ? BOX_TYPE_V3::CLOSED_LONG_CHAIN : BOX_TYPE_V3::CLOSED_SHORT_CHAIN;
    }
    return BOX_TYPE_V3::NONE;
  }
  static std::pair<Comp_type, std::vector<Macro_chain>> extract_macro_chains(
      const Game_state& state, const std::vector<int>& moves) {
    Comp_type ct;
    std::vector<Macro_chain> chains;
    auto v_cb= get_all_components(state, moves);
    chains.reserve(v_cb.size());
    ct.comps.reserve(v_cb.size());
    ct.type.reserve(v_cb.size());
    for(size_t i= 0; i < v_cb.size(); ++i) {
      auto type= classify_chain(v_cb[i]);
      chains.push_back({ type, static_cast<int>(v_cb[i].comp_boxes.size()) });
      ct.type.push_back(type);
      // 優化點：使用 std::move 避免深拷貝 vector
      ct.comps.push_back(std::move(v_cb[i].comp_boxes));
    }
    return { std::move(ct), std::move(chains) };
  }
  static int solve_stuck_board_macro2(std::vector<Macro_chain>& chains) {
    sort(chains.begin(), chains.end(),
        [](const Macro_chain& a, const Macro_chain& b) { return a.type > b.type; });
    int score= 0;
    int last_idx= chains.size() - 1;
    // 優化點：利用 index 取代 pop_back 以避免記憶體重整
    while(
        last_idx >= 0 && (chains[last_idx].type == BOX_TYPE_V3::HALF_CLOSED_SHORT_CHAIN ||
                             chains[last_idx].type == BOX_TYPE_V3::CLOSED_SHORT_CHAIN)) {
      score+= chains[last_idx].len;
      last_idx--;
    }
    int closed_long_chain_num= 0;
    for(int i= 0; i <= last_idx; ++i) {
      if(chains[i].type == BOX_TYPE_V3::HALF_CLOSED_LONG_CHAIN ||
          chains[i].type == BOX_TYPE_V3::HALF_CLOSED_SHORT_CHAIN) {
        closed_long_chain_num++;
      }
    }
    while(closed_long_chain_num > 1) {
      closed_long_chain_num--;
      score+= chains[last_idx].len;
      last_idx--;
    }
    // 傳入 reference 以及邊界 index
    score+= solve_stuck_board_macro2_rec(chains, last_idx);
    return score;
  }
  // 優化點：改為 const reference 與 index，根除遞迴產生的恐怖深拷貝
  static int solve_stuck_board_macro2_rec(
      const std::vector<Macro_chain>& chains, int end_idx) {
    if(end_idx < 0) return 0;
    auto type= chains[end_idx].type;
    auto box= chains[end_idx].len;
    int sacrifice= 2;
    if(type == BOX_TYPE_V3::CLOSED_LONG_CHAIN || type == BOX_TYPE_V3::LOOP) {
      sacrifice= 4;
    }
    int takeall= box;
    int doublecross= box - 2 * sacrifice;
    int remain= solve_stuck_board_macro2_rec(chains, end_idx - 1);
    if(type == BOX_TYPE_V3::CLOSED_LONG_CHAIN ||
        type == BOX_TYPE_V3::HALF_CLOSED_LONG_CHAIN) {
      return std::max(takeall + remain, doublecross - remain);
    } else if(type == BOX_TYPE_V3::SHORT_CHAIN_1BOX ||
              type == BOX_TYPE_V3::SHORT_CHAIN_2BOX) {
      return -takeall - remain;
    } else if(type == BOX_TYPE_V3::LOOP) {
      if(end_idx == 0) return -takeall;
      return std::min(-takeall - remain, -doublecross + remain);
    } else if(type == BOX_TYPE_V3::LONG_CHAIN) {
      if(end_idx == 0) return -takeall;
      return std::min(-takeall - remain, -doublecross + remain);
    }
    return 0;
  }
  // 輕量化邊界收集器，避免 Heap Allocation
  struct FastEdges {
    int e[4];
    int count= 0;
  };
  static void stuck_board_prune(
      Game_state& state, Comp_type& comp_type, std::vector<int>& moves) {
    // 優化點：不再回傳 std::vector<int>，改用 Stack 記憶體
    auto get_empty_edge_from_box= [](const Game_state& st, int box_idx) -> FastEdges {
      FastEdges res;
      auto [t, b, l, r]= Game_logic::box2edge[box_idx];
      if(!st.edges[t]) res.e[res.count++]= t;
      if(!st.edges[b]) res.e[res.count++]= b;
      if(!st.edges[l]) res.e[res.count++]= l;
      if(!st.edges[r]) res.e[res.count++]= r;
      return res;
    };
    std::vector<size_t> indices(comp_type.comps.size());
    std::iota(indices.begin(), indices.end(), 0);
    std::sort(indices.begin(), indices.end(), [&](size_t a, size_t b) {
      auto get_priority= [&](size_t idx) {
        BOX_TYPE_V3 t= comp_type.type[idx];
        //size_t comp_size= comp_type.comps[idx].size();
        if(t == BOX_TYPE_V3::CLOSED_SHORT_CHAIN ||
            t == BOX_TYPE_V3::HALF_CLOSED_SHORT_CHAIN)
          return 10;
        if(t == BOX_TYPE_V3::CLOSED_LONG_CHAIN) return 20;
        if(t == BOX_TYPE_V3::HALF_CLOSED_LONG_CHAIN) return 30;
        if(t == BOX_TYPE_V3::SHORT_CHAIN_2BOX) return 40;
        if(t == BOX_TYPE_V3::SHORT_CHAIN_1BOX) return 45;
        if(t == BOX_TYPE_V3::LOOP || t == BOX_TYPE_V3::LONG_CHAIN) return 50;
        return 60;
      };
      return get_priority(a) < get_priority(b);
    });
    for(size_t i= 0; i < indices.size(); ++i) {
      size_t idx= indices[i];
      const auto& cb= comp_type.comps[idx];
      auto type= comp_type.type[idx];
      if(type == BOX_TYPE_V3::NONE) {
        continue;
      } else if(type == BOX_TYPE_V3::CLOSED_SHORT_CHAIN ||
                type == BOX_TYPE_V3::HALF_CLOSED_SHORT_CHAIN) {
        auto empty_edges= get_empty_edge_from_box(state, cb[0]);
        moves.clear();
        moves.push_back(empty_edges.e[0]);
        return;
      } else if(type == BOX_TYPE_V3::CLOSED_LONG_CHAIN) {
        if(cb.size() > 4) {
          for(auto box_idx: cb) {
            if(state.box_degrees[box_idx] == 3) {
              auto empty_edges= get_empty_edge_from_box(state, box_idx);
              moves.clear();
              moves.push_back(empty_edges.e[0]);
              return;
            }
          }
        }
      } else if(type == BOX_TYPE_V3::HALF_CLOSED_LONG_CHAIN) {
        if(cb.size() > 2) {
          for(auto box_idx: cb) {
            if(state.box_degrees[box_idx] == 3) {
              auto empty_edges= get_empty_edge_from_box(state, box_idx);
              moves.clear();
              moves.push_back(empty_edges.e[0]);
              return;
            }
          }
        }
      }
      //else if(type == BOX_TYPE_V3::SHORT_CHAIN_1BOX) {
      //// remove 1 edge (actually this might not needed, cuz isomorphic will remove it too.)
      //auto empty_edges= get_empty_edge_from_box(state, cb[0]);
      //auto it= std::find(moves.begin(), moves.end(), empty_edges.e[0]);
      //if(it != moves.end()) { moves.erase(it); }
      //continue;
      //}
      else if(type == BOX_TYPE_V3::SHORT_CHAIN_2BOX) {
        auto empty_edges1= get_empty_edge_from_box(state, cb[0]);
        auto empty_edges2= get_empty_edge_from_box(state, cb[1]);
        for(int j= 0; j < empty_edges1.count; ++j) {
          if(is_boundary_edge(empty_edges1.e[j])) {
            auto it= std::find(moves.begin(), moves.end(), empty_edges1.e[j]);
            if(it != moves.end()) { moves.erase(it); }
          }
        }
        for(int j= 0; j < empty_edges2.count; ++j) {
          if(is_boundary_edge(empty_edges2.e[j])) {
            auto it= std::find(moves.begin(), moves.end(), empty_edges2.e[j]);
            if(it != moves.end()) { moves.erase(it); }
          }
        }
        continue;
      } else if(type == BOX_TYPE_V3::LOOP || type == BOX_TYPE_V3::LONG_CHAIN) {
        for(auto box_idx: cb) {
          auto empty_edges= get_empty_edge_from_box(state, box_idx);
          std::erase_if(moves, [&empty_edges](int target_val) {
            for(int j= 0; j < empty_edges.count; ++j) {
              if(empty_edges.e[j] == target_val) return true;
            }
            return false;
          });
        }
        continue;
      }
    }
  }
};
//class Stuck_board_v3 {
//public:
//static bool is_stuck_board(const Game_state& st) {
//for(auto deg: st.box_degrees) {
//if(deg == 0 || deg == 1) { return false; }
//}
//return true;
//}
//inline static bool is_boundary_edge(int edge) {
//if(edge < NUM_H_EDGES) {
//if(edge < BOARD_W) { return true; }
//if(edge >= BOARD_H * BOARD_W) { return true; }
//} else {
//int v_edge= edge - NUM_H_EDGES;
//int col= v_edge % (BOARD_W + 1);
//if(col == 0 || col == BOARD_W) { return true; }
//}
//return false;
//}
//static std::vector<Comp_boxes_v3> get_all_components(
//const Game_state& state, const std::vector<int>& moves) {
//std::vector<Comp_boxes_v3> result;
//if(moves.empty()) return result;
//int adj[NUM_EDGES][8];
//int adj_len[NUM_EDGES]= { 0 };
//for(int b= 0; b < NUM_BOXES; ++b) {
//if(state.box_degrees[b] == 4) continue;
//auto [t, bot, l, r]= Game_logic::box2edge[b];
//int edges[4];
//int e_cnt= 0;
//if(!state.edges[t]) edges[e_cnt++]= t;
//if(!state.edges[bot]) edges[e_cnt++]= bot;
//if(!state.edges[l]) edges[e_cnt++]= l;
//if(!state.edges[r]) edges[e_cnt++]= r;
//for(int i= 0; i < e_cnt; ++i) {
//for(int j= 0; j < e_cnt; ++j) {
//if(i != j) { adj[edges[i]][adj_len[edges[i]]++]= edges[j]; }
//}
//}
//}
//bool visited[NUM_EDGES]= { false };
//int q[NUM_EDGES];
//int box_buffer[NUM_EDGES * 2];
//for(int start_edge: moves) {
//if(visited[start_edge]) continue;
//int head= 0, tail= 0;
//q[tail++]= start_edge;
//visited[start_edge]= true;
//bool has_boundary= false;
//int box_cnt= 0;
//while(head < tail) {
//int curr= q[head++];
//if(is_boundary_edge(curr)) has_boundary= true;
//auto [b1, b2]= Game_logic::edge_to_box(curr);
//if(b1 != -1) box_buffer[box_cnt++]= b1;
//if(b2 != -1) box_buffer[box_cnt++]= b2;
//for(int i= 0; i < adj_len[curr]; ++i) {
//int neighbor= adj[curr][i];
//if(!visited[neighbor]) {
//visited[neighbor]= true;
//q[tail++]= neighbor;
//}
//}
//}
//if(box_cnt > 0) {
//std::sort(box_buffer, box_buffer + box_cnt);
//int unique_cnt= std::unique(box_buffer, box_buffer + box_cnt) - box_buffer;
//Comp_boxes_v3 cb;
//cb.has_boundary_edge= has_boundary;
////cb.num_deg3= 0;
//cb.comp_boxes.assign(box_buffer, box_buffer + unique_cnt);
//for(int b: cb.comp_boxes) {
////std::cout << "TRI " << cb.num_deg0 << std::endl;
////std::cout << "cb " << b << " " << (int)state.box_degrees[b] << std::endl;
//if((int)state.box_degrees[b] == 3) { cb.num_deg3++; }
//if((int)state.box_degrees[b] == 0) { cb.num_deg0++; }
//if((int)state.box_degrees[b] == 1) { cb.num_deg1++; }
//}
//result.push_back(std::move(cb));
//}
//}
//return result;
//}
//static BOX_TYPE_V3 classify_chain(const Comp_boxes_v3& cb) {
//int sz= cb.comp_boxes.size();
//if(cb.num_deg0 > 0 || cb.num_deg1 > 0) { return BOX_TYPE_V3::NONE; }
//if(cb.num_deg3 == 0) {
//if(!cb.has_boundary_edge) { return BOX_TYPE_V3::LOOP; }
//if(sz >= 3) {
//return BOX_TYPE_V3::LONG_CHAIN;
//} else {
//return (sz == 2) ? BOX_TYPE_V3::SHORT_CHAIN_2BOX : BOX_TYPE_V3::SHORT_CHAIN_1BOX;
//}
//} else if(cb.num_deg3 == 1) {
//return (sz >= 2) ? BOX_TYPE_V3::HALF_CLOSED_LONG_CHAIN
//: BOX_TYPE_V3::HALF_CLOSED_SHORT_CHAIN;
//} else if(cb.num_deg3 == 2) {
//return (sz >= 4) ? BOX_TYPE_V3::CLOSED_LONG_CHAIN : BOX_TYPE_V3::CLOSED_SHORT_CHAIN;
//}
//return BOX_TYPE_V3::NONE;
//}
//// Comp_type 包含 component boxes 以及 type
//// Macro_chain 是 component 的抽象形式
//static std::pair<Comp_type, std::vector<Macro_chain>> extract_macro_chains(
//const Game_state& state, const std::vector<int>& moves) {
//// ret
//Comp_type ct;
//std::vector<Macro_chain> chains;
//auto v_cb= get_all_components(state, moves);
//chains.reserve(v_cb.size());
//ct.comps.reserve(v_cb.size());
//ct.type.reserve(v_cb.size());
//for(size_t i= 0; i < v_cb.size(); ++i) {
//const auto& cb= v_cb[i];
//auto type= classify_chain(cb);
//chains.push_back({ type, static_cast<int>(cb.comp_boxes.size()) });
//ct.type.push_back(type);
//ct.comps.push_back(cb.comp_boxes);
//}
//return { ct, chains };
//}
//static int sb_counter;
//static int solve_stuck_board_macro2(std::vector<Macro_chain> chains) {
//sort(chains.begin(), chains.end(),
//[](Macro_chain& a, Macro_chain& b) { return a.type > b.type; });
//int score= 0;
//int last_idx= chains.size() - 1;
//while(chains[last_idx].type == BOX_TYPE_V3::HALF_CLOSED_SHORT_CHAIN ||
//chains[last_idx].type == BOX_TYPE_V3::CLOSED_SHORT_CHAIN) {
//score+= chains[last_idx].len;
//chains.pop_back();
//last_idx= chains.size() - 1;
//}
//int closed_long_chain_num= 0;
//for(size_t i= 0; i < chains.size(); ++i) {
//if(chains[i].type == BOX_TYPE_V3::HALF_CLOSED_LONG_CHAIN ||
//chains[i].type == BOX_TYPE_V3::HALF_CLOSED_SHORT_CHAIN) {
//closed_long_chain_num++;
//}
//}
////std::cout << "num: " << closed_long_chain_num << "\n";
//// keep takeall until only 1
//while(closed_long_chain_num > 1) {
//closed_long_chain_num--;
//score+= chains[chains.size() - 1].len;
//chains.pop_back();
//}
////std::reverse(chains.begin(), chains.end());
////std::cout << "score1: " << score << "\n";
////for(auto chain: chains) { std::cout << chain.type << "\n"; }
//auto remain= solve_stuck_board_macro2_rec(chains);
////std::cout << "score2: " << remain << "\n";
//score+= remain;
//return score;
//}
//static int solve_stuck_board_macro2_rec(std::vector<Macro_chain> chains) {
//if(chains.empty()) return 0;
//auto type= chains[chains.size() - 1].type;
//auto box= chains[chains.size() - 1].len;
//int sacrifice= 2;
//if(type == BOX_TYPE_V3::CLOSED_LONG_CHAIN || type == BOX_TYPE_V3::LOOP) {
//sacrifice= 4;
//}
//int takeall= box;
//int doublecross= box - 2 * sacrifice;
//chains.pop_back();
//auto remain= 0;
//if(chains.size() > 0) { remain= solve_stuck_board_macro2_rec(chains); }
//if(type == BOX_TYPE_V3::CLOSED_LONG_CHAIN ||
//type == BOX_TYPE_V3::HALF_CLOSED_LONG_CHAIN) {
//return std::max(takeall + remain, doublecross - remain);
//} else if(type == BOX_TYPE_V3::SHORT_CHAIN_1BOX) {
//return -takeall - remain;
//} else if(type == BOX_TYPE_V3::SHORT_CHAIN_2BOX) {
//return -takeall - remain;
//} else if(type == BOX_TYPE_V3::LOOP) {
//if(chains.size() == 0) return -takeall;
//// opponent is controller, use std::min to min our score.
//return std::min(-takeall - remain, -doublecross + remain);
//} else if(type == BOX_TYPE_V3::LONG_CHAIN) {
//if(chains.size() == 0) return -takeall;
////if(std::min(-takeall - remain, -doublecross + remain) == -takeall - remain) {
////std::cout << type << " takeall " << -takeall << "\n";
////} else {
////std::cout << type << " doublecross " << -doublecross << "\n";
////}
//return std::min(-takeall - remain, -doublecross + remain);
//}
//std::cout << "Shouldn't print\n";
//return 0;
//}
//static void stuck_board_prune(
//Game_state& state, Comp_type& comp_type, std::vector<int>& moves) {
//auto get_empty_edge_from_box= [](const Game_state& st,
//int box_idx) -> std::vector<int> {
//auto [t, b, l, r]= Game_logic::box2edge[box_idx];
//std::vector<int> mymoves;
//if(!st.edges[t]) mymoves.push_back(t);
//if(!st.edges[b]) mymoves.push_back(b);
//if(!st.edges[l]) mymoves.push_back(l);
//if(!st.edges[r]) mymoves.push_back(r);
//return mymoves;
//};
//// 1. 建立索引陣列，避免直接排序 comps 導致與 type 脫鉤
//std::vector<size_t> indices(comp_type.comps.size());
//std::iota(indices.begin(), indices.end(), 0);
//// 2. 根據 Chain 的緊急程度定義處理優先權
//std::sort(indices.begin(), indices.end(), [&](size_t a, size_t b) {
//// 傳入索引 (idx)，同時讀取 type 和 size
//auto get_priority= [&](size_t idx) {
//BOX_TYPE_V3 t= comp_type.type[idx];
//size_t comp_size= comp_type.comps[idx].size();
//// 優先權 1: 強制得分 (會獲得 Extra Turn 的操作)
//if(t == BOX_TYPE_V3::CLOSED_SHORT_CHAIN ||
//t == BOX_TYPE_V3::HALF_CLOSED_SHORT_CHAIN) {
//return 10;
//}
//// 優先權 2: 必須捨棄的硬骨頭 (長鏈犧牲 / Hard-hearted handing out)
//if(t == BOX_TYPE_V3::CLOSED_LONG_CHAIN) {
//// size > 4 的優先處理 (回傳 20)，否則延後 (回傳 25)
//return comp_size > 4 ? 20 : 25;
//}
//if(t == BOX_TYPE_V3::HALF_CLOSED_LONG_CHAIN) {
//// size > 2 的優先處理 (回傳 30)，否則延後 (回傳 35)
//return comp_size > 2 ? 30 : 35;
//}
//// 優先權 3: 可以安全下子的短鏈
//if(t == BOX_TYPE_V3::SHORT_CHAIN_1BOX || t == BOX_TYPE_V3::SHORT_CHAIN_2BOX) {
//return 40;
//}
//// 優先權 4: 需要保留到最後的危險區域
//if(t == BOX_TYPE_V3::LOOP || t == BOX_TYPE_V3::LONG_CHAIN) { return 50; }
//return 60; // NONE
//};
//return get_priority(a) < get_priority(b);
//});
//// 3. 依照排序後的順序進行剪枝操作
//for(size_t i= 0; i < indices.size(); ++i) {
//size_t idx= indices[i];
//const auto& cb= comp_type.comps[idx];
//auto type= comp_type.type[idx];
//// std::cout << "On " << static_cast<int>(type) << std::endl;
//if(type == BOX_TYPE_V3::NONE) {
//continue;
//} else if(type == BOX_TYPE_V3::CLOSED_SHORT_CHAIN ||
//type == BOX_TYPE_V3::HALF_CLOSED_SHORT_CHAIN) {
//// choose any empty edge
//auto empty_edges= get_empty_edge_from_box(state, cb[0]);
//moves.clear();
//moves.push_back(empty_edges[0]);
//return;
//} else if(type == BOX_TYPE_V3::CLOSED_LONG_CHAIN) {
//// choose any deg3 box
//if(cb.size() > 4) {
//for(auto box_idx: cb) {
//if(state.box_degrees[box_idx] == 3) {
//auto empty_edges= get_empty_edge_from_box(state, box_idx);
//moves.clear();
//moves.push_back(empty_edges[0]);
//return;
//}
//}
//}
//// This make problem.
////else {
////for(auto box_idx: cb) {
////if(state.box_degrees[box_idx] == 2) {
////auto empty_edges= get_empty_edge_from_box(state, box_idx);
////moves.clear();
////moves= empty_edges;
////return;
////}
////}
////}
//} else if(type == BOX_TYPE_V3::HALF_CLOSED_LONG_CHAIN) {
//// choose any deg3 box
//if(cb.size() > 2) {
//for(auto box_idx: cb) {
//if(state.box_degrees[box_idx] == 3) {
//auto empty_edges= get_empty_edge_from_box(state, box_idx);
//moves.clear();
//moves.push_back(empty_edges[0]);
//return;
//}
//}
//}
//}
//// This make problem.
////else {
////for(auto box_idx: cb) {
////if(state.box_degrees[box_idx] == 2) {
////auto empty_edges= get_empty_edge_from_box(state, box_idx);
////moves.clear();
////moves= empty_edges;
////return;
////}
////}
////}
//else if(type == BOX_TYPE_V3::LOOP || type == BOX_TYPE_V3::LONG_CHAIN) {
//// remove any edge, these subboard is not search target.
//for(auto box_idx: cb) {
//auto empty_edges= get_empty_edge_from_box(state, box_idx);
//std::erase_if(moves, [&empty_edges](int target_val) {
//return std::find(empty_edges.begin(), empty_edges.end(), target_val) !=
//empty_edges.end();
//});
//}
//return;
//}
//// This make problem.
////else if(type == BOX_TYPE_V3::SHORT_CHAIN_1BOX ||
////type == BOX_TYPE_V3::SHORT_CHAIN_2BOX) {
////for(auto box_idx: cb) {
////auto empty_edges= get_empty_edge_from_box(state, box_idx);
////std::erase_if(moves, [&empty_edges](int target_val) {
////return std::find(empty_edges.begin(), empty_edges.end(), target_val) !=
////empty_edges.end();
////});
////}
////return;
////}
//}
//}
//};
