#pragma once
#include "Fixed_vector.hpp"
#include "Game_state.hpp"
#include "Nimstring_tt.hpp"
#include <algorithm>
struct Nimstring_result {
  int winning_move= -1;
  int SG_value_all= -1;
  Fixed_vector<int, MAX_SUBBOARD> SG_value; // 只儲存真正參與 XOR 計算的 SG 值
  Fixed_vector<int, NUM_EDGES> winning_moves;
};
// Nimstring 類別用於處理點格棋中的 Nimstring 理論
class Nimstring {
public:
  // 介面改為接收預先算好的 Fixed_vector comps
  static Nimstring_result analyze(const Game_state& st,
      const Fixed_vector<edge_t, MAX_SUBBOARD>& comps, Nimstring_tt& nim_tt) {
    Nimstring_result res;
    int global_nim= 0;
    edge_t loony_mask= 0;  // 將所有可以全吃的子棋局合併成一個整體
    edge_t valid_edges= 0; // 紀錄所有子棋局中未佔用的邊
    // 1. 區分世界：獨立的溫和區 vs 互通的全吃區
    for(size_t i= 0; i < comps.size(); ++i) {
      // 還原區塊遮罩：將 0 (區塊內) 轉為 1，並過濾掉無效位元
      edge_t comp_mask= (~comps[i]) & game_logic::VALID_EDGES_MASK;
      edge_t remaining= comp_mask & ~st.edges;
      if(!remaining) continue; // 已經下完的區域直接略過
      valid_edges|= remaining; // 收集所有合法的剩餘邊
      // 動態判定：如果這個子棋局可以被先手「全吃」
      if(is_fully_eatable_wrapper(st, remaining)) {
        loony_mask|= remaining; // 併入宏觀全吃區
      } else {
        // 無法全吃，作為獨立溫和區計算 SG 並 XOR
        int sg= calculate_sg(st, remaining, nim_tt);
        res.SG_value.push_back(sg); // 記錄獨立子局的 SG
        global_nim^= sg;
      }
    }
    // 2. 跨區域合併：將所有「可全吃區域」當作一個整體的子棋局，交給 Nimstring 算法
    if(loony_mask) {
      int loony_sg= calculate_sg(st, loony_mask, nim_tt);
      res.SG_value.push_back(loony_sg); // 記錄合併後的宏觀 SG
      global_nim^= loony_sg;
    }
    res.SG_value_all= global_nim;
    // 3. 如果全局 Nim 值為 0，處於必敗態，沒有必勝步
    if(global_nim == 0) return res;
    // 4. 尋找必勝步：遍歷所有未佔用的邊
    edge_t moves= valid_edges;
    while(moves) {
      int move= game_logic::pop_lsb(moves);
      if(is_winning_first_move(st, move, comps, valid_edges, nim_tt)) {
        res.winning_moves.push_back(move);
        if(res.winning_move == -1) res.winning_move= move;
      }
    }
    return res;
  }
private:
  // --- 動態判定子棋局是否能被全吃 (改用 Fixed_vector 剪枝) ---
  static bool is_fully_eatable(
      Game_state st, edge_t remaining, Fixed_vector<edge_t, 256>& visited) {
    if(!remaining) return true; // 邊全被吃光，代表可以全吃
    if(std::find(visited.begin(), visited.end(), remaining) != visited.end())
      return false;
    visited.push_back(remaining);
    edge_t moves= remaining;
    while(moves) {
      int e= game_logic::pop_lsb(moves);
      Game_state next_st= st;
      int pts= game_logic::make_move(next_st, e);
      // 只要這步能得分，我們就繼續往下探尋
      if(pts > 0) {
        if(is_fully_eatable(next_st, remaining & ~((edge_t)1 << e), visited)) {
          return true;
        }
      }
    }
    return false;
  }
  // 包裝器：方便外部呼叫
  static bool is_fully_eatable_wrapper(Game_state st, edge_t remaining) {
    Fixed_vector<edge_t, 256> visited;
    return is_fully_eatable(st, remaining, visited);
  }
  // --- 輔助函數：評估合併後的全局 Nim 值 (改用 Fixed_vector) ---
  static int evaluate_merged_global_nim(const Game_state& st,
      const Fixed_vector<edge_t, MAX_SUBBOARD>& comps, Nimstring_tt& nim_tt) {
    int global_nim= 0;
    edge_t loony_mask= 0;
    for(size_t i= 0; i < comps.size(); ++i) {
      edge_t comp_mask= (~comps[i]) & game_logic::VALID_EDGES_MASK;
      edge_t remaining= comp_mask & ~st.edges;
      if(!remaining) continue;
      if(is_fully_eatable_wrapper(st, remaining)) {
        loony_mask|= remaining;
      } else {
        global_nim^= calculate_sg(st, remaining, nim_tt);
      }
    }
    if(loony_mask) { global_nim^= calculate_sg(st, loony_mask, nim_tt); }
    return global_nim;
  }
  // --- SG 計算 (全面換裝 Fixed_vector) ---
  static int calculate_sg(Game_state curr, edge_t remaining, Nimstring_tt& nim_tt) {
    if(!remaining) return 0;
    int cached_sg;
    if(nim_tt.lookup(remaining, cached_sg)) return cached_sg;
    Fixed_vector<edge_t, 512> end_states;
    Fixed_vector<edge_t, 512> visited; // 防止多個可全吃鏈合併造成的組合爆炸
    find_end_turn_states(curr, remaining, remaining, end_states, visited);
    uint64_t mex_set= 0;
    for(edge_t end_rem: end_states) {
      Game_state next_st= curr;
      next_st.edges|= (remaining ^ end_rem);
      mex_set|= (1ULL << calculate_sg(next_st, end_rem, nim_tt));
    }
    int mex= __builtin_ctzll(~mex_set);
    nim_tt.store(remaining, mex);
    return mex;
  }
  // --- DFS 尋找回合結束的所有狀態 (改用 Fixed_vector 進行局部無記憶體剪枝) ---
  static void find_end_turn_states(Game_state curr, edge_t orig_remaining,
      edge_t curr_remaining, Fixed_vector<edge_t, 512>& results,
      Fixed_vector<edge_t, 512>& visited) {
    if(std::find(visited.begin(), visited.end(), curr_remaining) != visited.end()) return;
    visited.push_back(curr_remaining);
    edge_t moves= curr_remaining;
    while(moves) {
      int e= game_logic::pop_lsb(moves);
      Game_state next_st= curr;
      int pts= game_logic::make_move(next_st, e);
      edge_t new_rem= curr_remaining & ~((edge_t)1 << e);
      if(pts > 0) {
        find_end_turn_states(next_st, orig_remaining, new_rem, results, visited);
      } else {
        if(std::find(results.begin(), results.end(), new_rem) == results.end()) {
          results.push_back(new_rem);
        }
      }
    }
  }
  // --- 判斷必勝步 (改用 Fixed_vector) ---
  static bool is_winning_first_move(Game_state st, int move,
      const Fixed_vector<edge_t, MAX_SUBBOARD>& comps, edge_t valid_edges,
      Nimstring_tt& nim_tt) {
    int pts= game_logic::make_move(st, move);
    if(pts > 0) {
      Fixed_vector<Game_state, 512> end_states;
      Fixed_vector<edge_t, 512> visited;
      // valid_edges 已經計算過，這裡取交集獲得剩餘的邊
      find_global_end_turn_states(st, valid_edges & ~st.edges, end_states, visited);
      for(const auto& end_st: end_states) {
        if(evaluate_merged_global_nim(end_st, comps, nim_tt) == 0) return true;
      }
      return false;
    } else {
      return evaluate_merged_global_nim(st, comps, nim_tt) == 0;
    }
  }
  static void find_global_end_turn_states(Game_state curr, edge_t remaining,
      Fixed_vector<Game_state, 512>& results, Fixed_vector<edge_t, 512>& visited) {
    if(std::find(visited.begin(), visited.end(), remaining) != visited.end()) return;
    visited.push_back(remaining);
    edge_t moves= remaining;
    while(moves) {
      int e= game_logic::pop_lsb(moves);
      Game_state next_st= curr;
      int pts= game_logic::make_move(next_st, e);
      edge_t new_rem= remaining & ~((edge_t)1 << e);
      if(pts > 0) {
        find_global_end_turn_states(next_st, new_rem, results, visited);
      } else {
        bool dup= false;
        for(const auto& r: results) {
          if(r.edges == next_st.edges) {
            dup= true;
            break;
          }
        }
        if(!dup) results.push_back(next_st);
      }
    }
  }
};
