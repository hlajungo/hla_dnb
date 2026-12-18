#pragma once
#include "../Board_isomorhpic.hpp"
#include "../Game_state.hpp"
#include "../Monitor_stats.hpp"
#include "../Nimstring.hpp"
#include "../Nimstring_tt.hpp"
#include "../Order_move.hpp"
#include "../Stuckboard.hpp"
#include "../TT.hpp"
#include "../TT_isomorphic.hpp"
#include "ai_global.hpp"
#include <algorithm>
#include <chrono>
#include <string>
#include <vector>
template<typename Tracker= Dummy_stats> class Negamax_tt_stuckboard_nimstring {
private:
  int max_depth;
  Tracker stats;
  TT<Tracker> tt;
  Nimstring_tt nim_tt; // 全域 Nimstring TT
  bool use_time_limit= false;
  std::chrono::steady_clock::time_point end_time;
  uint64_t node_counter= 0;
  inline void check_time() {
    if(use_time_limit && (++node_counter & 4095) == 0) {
      if(std::chrono::steady_clock::now() >= end_time) { throw Timeout_exception(); }
    }
  }
  int negamax(Game_state state, int depth, int alpha, int beta) {
    check_time();
    stats.on_node_visit(depth);
    if(game_logic::is_terminal(state)) {
      stats.on_leaf_node();
      return 0;
    }
    if(depth <= 0) {
      stats.on_leaf_node();
      return 0;
    }
    TT_out tt_res;
    int tt_best_move= 255;
    auto c_info= TT_isomorphic::get_canonical_info(state);
    if(tt.lookup(c_info.canonical_state, tt_res)) {
      if(tt_res.depth >= depth) {
        stats.on_tt_useful_hit();
        if(tt_res.bound == Bound::EXACT)
          return tt_res.value;
        else if(tt_res.bound == Bound::LOWER)
          alpha= std::max(alpha, static_cast<int>(tt_res.value));
        else if(tt_res.bound == Bound::UPPER)
          beta= std::min(beta, static_cast<int>(tt_res.value));
        if(alpha >= beta) return tt_res.value;
      }
      if(tt_res.best_move != 255) {
        tt_best_move=
            c_info.inverse_map ? c_info.inverse_map[tt_res.best_move] : tt_res.best_move;
      }
    }
    int original_alpha= alpha;
    stats.on_interior_node(depth);
    edge_t moves= game_logic::get_legal_moves(state);
    int num_empty_edges= game_logic::get_edge_num(moves);
    int nim_best_move= 255;
    auto isforce= false;
    // 【神級優化 1】：將分類提早，為後續所有的條件剪枝做準備
    Ordered_moves ordered= Order_move::get_deg3012_moves(state, moves);
    // ==========================================
    // 1. Stuck Board 數學速解與圖論剪枝
    // ==========================================
    if(num_empty_edges <= 16) {
      stats.on_stuck_board_check();
      auto [comp_type, macro_chains]= Stuck_board::extract_macro_chains(state, moves);
      if(Stuck_board::is_stuck_board(state)) {
        stats.on_stuck_board_detected();
        int stuck_board_score= Stuck_board::solve_stuck_board_macro2(macro_chains);
        TT_out new_tt;
        new_tt.bound= Bound::EXACT;
        new_tt.value= static_cast<int16_t>(stuck_board_score);
        new_tt.depth= 127;
        new_tt.best_move= 255;
        tt.insert(c_info.canonical_state, new_tt);
        return stuck_board_score;
      }
      int original_move_count= game_logic::get_edge_num(moves);
      isforce= Stuck_board::stuck_board_prune(state, comp_type, moves);
      int pruned_move_count= game_logic::get_edge_num(moves);
      if(original_move_count > pruned_move_count) {
        stats.on_stuck_board_pruned(original_move_count - pruned_move_count);
      }
      if(isforce) goto SEARCH_START;
      // 【神級優化 2】：Nimstring 只有在沒有吃格、且圖形完全解耦時才運作！
      // 避免了在 Mid-turn (回合中) 計算毫無意義的 SG 值，NPS 將重回巔峰。
      if(ordered.captures == 0) {
        bool is_fully_decomposed= true;
        for(auto type: comp_type.type) {
          if(type == BOX_TYPE::NONE) {
            is_fully_decomposed= false;
            break;
          }
        }
        if(is_fully_decomposed) {
          nim_best_move= Nimstring::get_nim_winning_move(state, comp_type, nim_tt);
        }
      }
    }
SEARCH_START:
    int best_value= -INF;
    int best_move_in_node= 255;
    int move_index= 0;
    auto evaluate_move= [&](int move) {
      move_index++;
      stats.on_move_evaluated(depth);
      Game_state next_state= state;
      int points_gained= game_logic::make_move(next_state, move);
      int val;
      if(points_gained > 0) {
        val= points_gained +
             negamax(next_state, depth, alpha - points_gained, beta - points_gained);
      } else {
        val= points_gained - negamax(next_state, depth - 1, -beta + points_gained,
                                 -alpha + points_gained);
      }
      if(val > best_value) {
        best_value= val;
        best_move_in_node= move;
      }
      if(best_value > alpha) { alpha= best_value; }
    };
    auto process_moves= [&](edge_t current_moves) {
      while(current_moves) {
        int move= game_logic::pop_lsb(current_moves);
        // 必須檢查 test_bit，防止走到已被 TT 或 Nim 走過的步
        if(game_logic::test_bit(moves, move)) {
          evaluate_move(move);
          if(alpha >= beta) {
            stats.on_ab_cutoff(move_index, depth);
            return true;
          }
        }
      }
      return false;
    };
    if(isforce) {
      while(moves) {
        int move= game_logic::pop_lsb(moves);
        game_logic::clear_bit(moves, move);
        evaluate_move(move);
        if(alpha >= beta) {
          stats.on_ab_cutoff(move_index, depth);
          goto Write_TT;
        }
      }
      goto Write_TT;
    }
    if(tt_best_move != 255 && game_logic::test_bit(moves, tt_best_move)) {
      evaluate_move(tt_best_move);
      game_logic::clear_bit(moves, tt_best_move);
      if(alpha >= beta) {
        stats.on_ab_cutoff(move_index, depth);
        goto Write_TT;
      }
    }
    if(nim_best_move != 255 && game_logic::test_bit(moves, nim_best_move)) {
      evaluate_move(nim_best_move);
      game_logic::clear_bit(moves, nim_best_move);
      if(alpha >= beta) {
        stats.on_ab_cutoff(move_index, depth);
        goto Write_TT;
      }
    }
    Board_isomorphic::filter_moves(state, moves);
    // 【神級優化 3】：Free Move Theorem (強制吃格剪枝)
    if(alpha < beta) {
      if(ordered.captures) {
        // 如果有格子吃，走安全步是絕對的數學劣勢！直接從搜尋樹中抹除。
        // 我們只搜「吃格 (Captures)」與「主動送分 (Giveaways, 用於 Double-cross)」
        if(!process_moves(ordered.captures)) { process_moves(ordered.giveaways); }
      } else {
        // 沒有格子吃時的正常順序：安全步優先，最後送分
        if(!process_moves(ordered.safes)) { process_moves(ordered.giveaways); }
      }
    }
Write_TT:
    TT_out new_tt;
    new_tt.value= static_cast<int16_t>(best_value);
    new_tt.depth= static_cast<int8_t>(depth);
    new_tt.best_move=
        static_cast<uint8_t>((best_move_in_node != 255 && c_info.forward_map)
                                 ? c_info.forward_map[best_move_in_node]
                                 : best_move_in_node);
    if(best_value <= original_alpha)
      new_tt.bound= Bound::UPPER;
    else if(best_value >= beta)
      new_tt.bound= Bound::LOWER;
    else
      new_tt.bound= Bound::EXACT;
    tt.insert(c_info.canonical_state, new_tt);
    return best_value;
  }
  std::vector<int> extract_pv(Game_state state, int root_best_move) {
    std::vector<int> pv;
    if(root_best_move == -1 || root_best_move == 255) { return pv; }
    pv.push_back(root_best_move);
    game_logic::make_move(state, root_best_move);
    int empty_edges= game_logic::get_empty_edge_num(state.edges);
    for(int i= 0; i < empty_edges; ++i) {
      if(game_logic::is_terminal(state)) break;
      auto c_info= TT_isomorphic::get_canonical_info(state);
      TT_out tt_res;
      if(tt.lookup(c_info.canonical_state, tt_res) && tt_res.best_move != 255) {
        int real_move=
            c_info.inverse_map ? c_info.inverse_map[tt_res.best_move] : tt_res.best_move;
        pv.push_back(real_move);
        game_logic::make_move(state, real_move);
      } else {
        break;
      }
    }
    return pv;
  }
public:
  Negamax_tt_stuckboard_nimstring(
      int depth= 24, size_t tt_capacity= 1 << 24, size_t nim_capacity= 1 << 20)
      : max_depth(depth), tt(tt_capacity, &stats), nim_tt(nim_capacity) {}
  const Tracker& get_stats() const { return stats; }
  bool save_tt_to_disk(const std::string& filename) const {
    return tt.save_to_disk(filename);
  }
  bool load_tt_from_disk(const std::string& filename) {
    return tt.load_from_disk(filename);
  }
  ai_global::Search_result get_search_result(
      const Game_state& root_state, int depth_limit, bool find_all_scores= false) {
    ai_global::Search_result result;
    result.best_move= -1;
    result.best_score= -INF;
    result.all_move_scores.assign(NUM_EDGES, -INF);
    edge_t moves= game_logic::get_legal_moves(root_state);
    int move_size= game_logic::get_edge_num(moves);
    stats.on_search_start(depth_limit, move_size);
    if(!moves) {
      stats.on_search_end();
      return result;
    }
    // 根節點解析維持原樣，但加入預先排序以適配後方流程
    //Ordered_moves ordered= Order_move::get_deg3012_moves(root_state, moves);
    if(move_size <= 16) {
      stats.on_stuck_board_check();
      auto [comp_type, macro_chains]=
          Stuck_board::extract_macro_chains(root_state, moves);
      int original_move_count= game_logic::get_edge_num(moves);
      Stuck_board::stuck_board_prune(root_state, comp_type, moves);
      int pruned_move_count= game_logic::get_edge_num(moves);
      if(original_move_count > pruned_move_count) {
        stats.on_stuck_board_pruned(original_move_count - pruned_move_count);
      }
    }
    Board_isomorphic::filter_moves(root_state, moves);
    int best_move= -1;
    int best_value= -INF;
    int alpha= -INF;
    int beta= INF;
    int move_index= 0;
    while(moves) {
      int move= game_logic::pop_lsb(moves);
      move_index++;
      Game_state next_state= root_state;
      int points_gained= game_logic::make_move(next_state, move);
      int val;
      int current_alpha= find_all_scores ? -INF : alpha;
      int current_beta= find_all_scores ? INF : beta;
      if(points_gained > 0) {
        val= points_gained + negamax(next_state, depth_limit,
                                 current_alpha - points_gained,
                                 current_beta - points_gained);
      } else {
        val= points_gained - negamax(next_state, depth_limit - 1,
                                 -current_beta + points_gained,
                                 -current_alpha + points_gained);
      }
      result.all_move_scores[move]= val;
      if(val > best_value) {
        best_value= val;
        best_move= move;
      }
      if(!find_all_scores && val > alpha) { alpha= val; }
      if(alpha >= beta) {
        stats.on_ab_cutoff(move_index, depth_limit);
        break;
      }
    }
    Board_isomorphic::restore(root_state, result);
    stats.on_search_end();
    if(best_move != -1 && result.all_move_scores[best_move] == -INF) {
      for(int i= 0; i < NUM_EDGES; ++i) {
        if(result.all_move_scores[i] == best_value) {
          best_move= i;
          break;
        }
      }
    }
    result.best_move= best_move;
    result.best_score= best_value;
    result.best_path= extract_pv(root_state, best_move);
    return result;
  }
  void set_time_limit(int seconds) {
    end_time= std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    use_time_limit= true;
    node_counter= 0;
  }
  void clear_time_limit() { use_time_limit= false; }
};
