#pragma once
#include "game.hpp"
/*
 */
struct Comp_boxes_v2 {
  bool has_boundary_edge;
  int num_deg3;
  std::vector<int> comp_boxes;
};
/*
 */
enum class BOX_TYPE_V2 {
  NONE= 1,
  SHORT_CHAIN,
  LONG_CHAIN,
  LOOP,
  HALF_CLOSED_SHORT_CHAIN,
  CLOSED_SHORT_CHAIN,
  HALF_CLOSED_LONG_CHAIN,
  CLOSED_LONG_CHAIN
};
constexpr std::string_view to_string(BOX_TYPE_V2 type) {
  switch(type) {
  case BOX_TYPE_V2::NONE: return "NONE";
  case BOX_TYPE_V2::SHORT_CHAIN: return "SHORT_CHAIN";
  case BOX_TYPE_V2::LONG_CHAIN: return "LONG_CHAIN";
  case BOX_TYPE_V2::LOOP: return "LOOP";
  case BOX_TYPE_V2::HALF_CLOSED_SHORT_CHAIN: return "HALF_CLOSED_SHORT_CHAIN";
  case BOX_TYPE_V2::CLOSED_SHORT_CHAIN: return "CLOSED_SHORT_CHAIN";
  case BOX_TYPE_V2::HALF_CLOSED_LONG_CHAIN: return "HALF_CLOSED_LONG_CHAIN";
  case BOX_TYPE_V2::CLOSED_LONG_CHAIN: return "CLOSED_LONG_CHAIN";
  default: return "UNKNOWN";
  }
}
// 多載 operator<<，讓你之後可以直接 std::cout << BOX_TYPE_V2::LOOP;
inline std::ostream& operator<<(std::ostream& os, BOX_TYPE_V2 type) {
  return os << to_string(type);
}
/*
 */
struct Stuck_board_v2_stats {
  std::vector<BOX_TYPE_V2> box_type{ NUM_BOXES, BOX_TYPE_V2::NONE };
  int num_subboard= 0;
  // basic
  int total_short_chains() const { return short_chain_1box + short_chain_2box; }
  int short_chain_1box= 0;
  int short_chain_2box= 0;
  //
  int long_chain= 0;
  int loop= 0;
  int total_long_and_loop_boxes= 0;
  // stuck board extend.
  int half_closed_short_chain= 0;
  int closed_short_chain= 0;
  int total_ext_short_chain_boxes= 0;
  //
  int half_closed_long_chain= 0;
  int closed_long_chain= 0;
  int total_ext_long_chain_boxes= 0;
};
/* For Stuck Board method.
 */
class Stuck_board_v2 {
public:
  static bool is_stuck_board(const Game_state& st) {
    for(auto deg: st.box_degrees) {
      // deg 是 box 目前的邊數
      // 若 deg == 0，則沒有邊畫過, 有 4 空邊
      // 若 deg == 4，則邊全部畫過, 有 0 空邊
      if(deg == 0 || deg == 1) { return false; }
    }
    return true;
  }
  inline static bool is_boundary_edge(int edge) {
    if(edge < NUM_H_EDGES) {
      // Hor edge
      if(edge < BOARD_W) { return true; }
      if(edge >= BOARD_H * BOARD_W) { return true; }
    } else {
      // Ver edge
      int v_edge= edge - NUM_H_EDGES;
      int col= v_edge % (BOARD_W + 1);
      if(col == 0 || col == BOARD_W) { return true; }
    }
    return false;
  }
  static std::vector<Comp_boxes_v2> get_all_components(
      const Game_state& state, const std::vector<int>& moves) {
    std::vector<Comp_boxes_v2> result;
    if(moves.empty()) return result;
    // 1. 使用固定大小陣列建立 Adjacency List (每個邊最多與 6 條邊相鄰)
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
    // 2. 靜態陣列 BFS
    bool visited[NUM_EDGES]= { false };
    int q[NUM_EDGES];
    int box_buffer[NUM_EDGES * 2]; // 用來暫存遍歷到的 box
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
      // 3. 整理遍歷到的 Component
      if(box_cnt > 0) {
        std::sort(box_buffer, box_buffer + box_cnt);
        int unique_cnt= std::unique(box_buffer, box_buffer + box_cnt) - box_buffer;
        Comp_boxes_v2 cb;
        cb.has_boundary_edge= has_boundary;
        cb.num_deg3= 0;
        cb.comp_boxes.assign(box_buffer, box_buffer + unique_cnt);
        // 計算 deg == 3 的格子數量
        for(int b: cb.comp_boxes) {
          if((int)state.box_degrees[b] == 3) { cb.num_deg3++; }
        }
        result.push_back(std::move(cb));
      }
    }
    return result;
  }
  // 分類六種 cb
  static BOX_TYPE_V2 classify_chain(const Comp_boxes_v2& cb) {
    int sz= cb.comp_boxes.size();
    // LOOP / LONG_CHAIN / SHORT_CHAIN 不會有 deg3 box
    if(cb.num_deg3 == 0) {
      if(!cb.has_boundary_edge) { return BOX_TYPE_V2::LOOP; }
      return (sz >= 3) ? BOX_TYPE_V2::LONG_CHAIN : BOX_TYPE_V2::SHORT_CHAIN;
    }
    // HALF_CLOSED_LONG_CHAIN / HALF_CLOSED_SHORT_CHAIN 有一個 deg3 box
    else if(cb.num_deg3 == 1) {
      return (sz >= 2) ? BOX_TYPE_V2::HALF_CLOSED_LONG_CHAIN
                       : BOX_TYPE_V2::HALF_CLOSED_SHORT_CHAIN;
    }
    // CLOSED_LONG_CHAIN / CLOSED_SHORT_CHAIN 有兩個 deg3 box
    else if(cb.num_deg3 == 2) {
      return (sz >= 4) ? BOX_TYPE_V2::CLOSED_LONG_CHAIN : BOX_TYPE_V2::CLOSED_SHORT_CHAIN;
    }
    return BOX_TYPE_V2::NONE;
  }
  // ★ 新增：取得吃掉 deg == 3 格子的必勝邊
  static int get_winning_edge(const Game_state& state, const Comp_boxes_v2& cb) {
    for(int box: cb.comp_boxes) {
      if(state.box_degrees[box] == 3) {
        auto [t, b, l, r]= Game_logic::box2edge[box];
        if(!state.edges[t]) return t;
        if(!state.edges[b]) return b;
        if(!state.edges[l]) return l;
        if(!state.edges[r]) return r;
      }
    }
    return -1;
  }
  /* Making Stuck_board_v2_stats from Game_state
   */
  static Stuck_board_v2_stats get_stuck_board_stats(
      const Game_state& state, const std::vector<int>& moves) {
    Stuck_board_v2_stats stats;
    /* 1. Game_state to Com Boxes
     */
    auto v_cb= get_all_components(state, moves);
    for(auto& cb: v_cb) {
      /* 2. Classify
       */
      BOX_TYPE_V2 type= classify_chain(cb);
      //if(type == BOX_TYPE_V2::NONE) { std::cout << "FOUND NONE\n"; }
      // LONG_CHAIN
      if(type == BOX_TYPE_V2::LONG_CHAIN) {
        for(auto b: cb.comp_boxes) stats.box_type[b]= BOX_TYPE_V2::LONG_CHAIN;
        stats.long_chain++;
        stats.total_long_and_loop_boxes+= cb.comp_boxes.size();
      }
      // SHORT_CHAIN
      else if(type == BOX_TYPE_V2::SHORT_CHAIN) {
        //for(auto b: cb.comp_boxes) stats.box_type[b]= BOX_TYPE_V2::SHORT_CHAIN;
        if(cb.comp_boxes.size() == 1)
          stats.short_chain_1box++;
        else if(cb.comp_boxes.size() == 2)
          stats.short_chain_2box++;
      }
      // LOOP
      else if(type == BOX_TYPE_V2::LOOP) {
        //for(auto b: cb.comp_boxes) stats.box_type[b]= BOX_TYPE_V2::LOOP;
        stats.loop++;
        stats.total_long_and_loop_boxes+= cb.comp_boxes.size();
      }
      // New subboard
      // HALF_CLOSED_SHORT_CHAIN
      else if(type == BOX_TYPE_V2::HALF_CLOSED_SHORT_CHAIN) {
        //for(auto b: cb.comp_boxes)
        //stats.box_type[b]= BOX_TYPE_V2::HALF_CLOSED_SHORT_CHAIN;
        stats.half_closed_short_chain++;
        stats.total_ext_short_chain_boxes+= cb.comp_boxes.size();
      }
      // CLOSED_SHORT_CHAIN
      else if(type == BOX_TYPE_V2::CLOSED_SHORT_CHAIN) {
        //for(auto b: cb.comp_boxes) stats.box_type[b]= BOX_TYPE_V2::CLOSED_SHORT_CHAIN;
        stats.closed_short_chain++;
        stats.total_ext_short_chain_boxes+= cb.comp_boxes.size();
      }
      // HALF_CLOSED_LONG_CHAIN
      else if(type == BOX_TYPE_V2::HALF_CLOSED_LONG_CHAIN) {
        //for(auto b: cb.comp_boxes) stats.box_type[b]= BOX_TYPE_V2::HALF_CLOSED_LONG_CHAIN;
        stats.half_closed_long_chain++;
        stats.total_ext_long_chain_boxes+= cb.comp_boxes.size();
      }
      // CLOSED_LONG_CHAIN
      else if(type == BOX_TYPE_V2::CLOSED_LONG_CHAIN) {
        //for(auto b: cb.comp_boxes) stats.box_type[b]= BOX_TYPE_V2::CLOSED_LONG_CHAIN;
        stats.closed_long_chain++;
        stats.total_ext_long_chain_boxes+= cb.comp_boxes.size();
      }
    }
    return stats;
  }
  static int get_score_from_stats(
      const Game_state& state, const Stuck_board_v2_stats& stats, bool& controller) {
    /* Logic Brief
1. 追求 Controller 的原因
因為 Controller 可以在 Long Chain 和 Loop 上有控制權，若棋局沒有 Long Chain 或 Loop，就不需去追求 Controller。
2. 邏輯架構
若有 Ext Short Chain
  全吃 Ext Short Chain
-
若沒有 Long Chain 或 Loop // 不用追求 Controller
  全吃 Ext Long Chain
  計算 Short Chain
  統合 Ext Short Chain, Ext Long Chain, Short Chain 分數，退出
否則 // 需要追求 Controller
  若 Short Chain Controller 不是當前玩家 且 有 Ext Long Chain
    犧牲一個 Ext Long Chain, 並讓自己成為 Controller
  否則若 Short Chain Controller 不是當前玩家 且 沒有 Ext Long Chain
    接受 Controller 是對方
  否則若 Short Chain Controller 是自己
    吃光 Ext Long Chain
  -
  計算 Long Chain 和 Loop 分數
  根據 Controller 確認分數
  統合 Ext Short Chain, Ext Long Chain, Short Chain, Long Chain+Loop 分數, 退出
 */
    // 1.
    int short_chain_score= 0;
    bool odd_1box= stats.short_chain_1box % 2;
    bool odd_2box= stats.short_chain_2box % 2;
    if(odd_1box && odd_2box)
      short_chain_score= 1;
    else if(odd_1box && !odd_2box)
      short_chain_score= -1;
    else if(!odd_1box && odd_2box)
      short_chain_score= -2;
    else // 若沒有 Short Chain, 會剛好正確的給出分數 0
      short_chain_score= 0;
    // 2.
    if(stats.long_chain + stats.loop == 0) {
      controller= state.current_player;
      return stats.total_ext_short_chain_boxes + stats.total_ext_long_chain_boxes +
             short_chain_score;
    } else {
      bool short_chain_controller= (stats.total_short_chains() % 2 == 1)
                                       ? state.current_player
                                       : !state.current_player;
      int ext_long_chain_score= stats.total_ext_long_chain_boxes;
      // 用一個 Ext Long Chain 把 Controller 改過來
      if(short_chain_controller != state.current_player &&
          stats.half_closed_long_chain + stats.closed_long_chain > 0) {
        controller= state.current_player;
        // 我方優先選擇送分少的
        if(stats.half_closed_long_chain > 0) {
          ext_long_chain_score-= 4;
        } else {
          ext_long_chain_score-= 8;
        }
      }
      // 接受原本 Controller
      else {
        controller= short_chain_controller;
      }
      // 3
      int long_chain_sacrifice= stats.loop * 4 + stats.long_chain * 2;
      if(stats.loop + stats.long_chain > 0) {
        if(stats.long_chain > 0) {
          long_chain_sacrifice-= 2;
        } else {
          long_chain_sacrifice-= 4;
        }
      }
      // 此變量是"後手下在 Long Chain + Loop 且遵循 Control Move 下法的分數"
      // 若 Controller 是對方，且 lalsd 是 -1 分，此 -1 分是對手的利益，對我方是 +1 分。
      int long_and_loop_score_diff=
          stats.total_long_and_loop_boxes - 2 * long_chain_sacrifice;
      if(controller != state.current_player) { long_and_loop_score_diff*= -1; }
      //std::cout << "--- Score eva ---" << "\n"
      //<< "controller: " << controller << "\n"
      //<< "ext short: " << stats.total_ext_short_chain_boxes << "\n"
      //<< "short: " << short_chain_score << "\n"
      //<< "ext long: " << ext_long_chain_score << "\n"
      //<< "long: " << long_and_loop_score_diff << "\n";
      // 5.
      return stats.total_ext_short_chain_boxes //
             + short_chain_score               //
             + ext_long_chain_score            //
             + long_and_loop_score_diff;
    }
  }
  static int evaluate_stuck_board_bak(const Game_state& state,
      const std::vector<int>& moves, Stuck_board_v2_stats& stats, bool& controller) {
    //Stuck_board_v2_stats stats= get_stuck_board_stats(state, moves);
    stats= get_stuck_board_stats(state, moves);
    //print_stats(stats);
    //bool noneedcontroller;
    // 此 score_diff 不包括棋盤原先分數
    int score_diff= get_score_from_stats(state, stats, controller);
    //score_diff+= state.scores[state.current_player] - state.scores[!state.current_player];
    //std::cout << "is control" << (controller != state.current_player) << "\n";
    //if(noneedcontroller == true) {
    //controller= state.current_player;
    //return score_diff;
    //}
    //if(noneedcontroller == true) { return -INF; }
    // 分數是負分，由對手控制。
    //if(controller == state.current_player) {
    // 若我方 Control 且是負分，代表我方用 Controller Move 讓對方有更多分數，返回 -INF
    //return (score_diff < 0) ? -INF : score_diff;
    //} else {
    // 若對手 Control 且是正分，代表對手用 Controller Move 讓我方有更多分數，返回 -INF
    //return (score_diff > 0) ? -INF : score_diff;
    //return -INF;
    //}
    return score_diff;
  }
  /* Interface for outside calling
   * return -INF if "controll moves" not winning or losing.
   */
  static int evaluate_stuck_board(const Game_state& state, const std::vector<int>& moves,
      Stuck_board_v2_stats& stats, bool& controller) {
    stats= get_stuck_board_stats(state, moves);
    // score_diff 是一個 Negamax 搜索結果，不包括棋盤原先分數
    // Controller 代表其中一方必定可到達此分數
    int score_diff= get_score_from_stats(state, stats, controller);
    return score_diff;
  }
  static void print_stats(const Stuck_board_v2_stats& stats) {
    std::cout << "=== Stuck Board Stats ===\n"
              << "Num Subboards           : " << stats.num_subboard << "\n"
              << "-------------------------\n"
              << "Short Chains (1 Box)    : " << stats.short_chain_1box << "\n"
              << "Short Chains (2 Box)    : " << stats.short_chain_2box << "\n"
              << "Total Short Chains      : " << stats.total_short_chains() << "\n"
              << "-------------------------\n"
              << "Half Closed Short Chain : " << stats.half_closed_short_chain << "\n"
              << "Closed Short Chain      : " << stats.closed_short_chain << "\n"
              << "Total Ext Short Boxes   : " << stats.total_ext_short_chain_boxes << "\n"
              << "-------------------------\n"
              << "Half Closed Long Chain  : " << stats.half_closed_long_chain << "\n"
              << "Closed Long Chain       : " << stats.closed_long_chain << "\n"
              << "Total Ext Long Boxes    : " << stats.total_ext_long_chain_boxes << "\n"
              << "-------------------------\n"
              << "Long Chains             : " << stats.long_chain << "\n"
              << "Loops                   : " << stats.loop << "\n"
              << "Long/Loop Total Boxes   : " << stats.total_long_and_loop_boxes << "\n"
              << "=========================\n";
    std::cout << "Box Type : \n";
    for(int i= 0; i < NUM_BOXES; ++i) { std::cout << stats.box_type[i] << "\n"; }
  }
private:
};
