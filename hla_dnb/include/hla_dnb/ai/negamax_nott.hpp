#pragma once
#include "../Board_isomorhpic.hpp"
#include "../Game_state.hpp"
#include "../Monitor_stats.hpp"
#include "../Order_move.hpp"
#include "../Stuckboard.hpp"
#include "ai_global.hpp"
#include <algorithm>
#include <chrono>
#include <string>
#include <vector>
template<typename Tracker= Dummy_stats> class Negamax_no_tt {
private:
  int max_depth;
  Tracker stats;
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
    // 移除所有 TT lookup 邏輯
    stats.on_interior_node(depth);
    edge_t moves= game_logic::get_legal_moves(state);
    int num_empty_edges= game_logic::get_edge_num(moves);
    if(num_empty_edges <= 10) {
      stats.on_stuck_board_check();
      auto [comp_type, macro_chains]= Stuck_board::extract_macro_chains(state, moves);
      if(Stuck_board::is_stuck_board(state)) {
        stats.on_stuck_board_detected();
        int stuck_board_score= Stuck_board::solve_stuck_board_macro2(macro_chains);
        // 移除 TT insert
        return stuck_board_score;
      }
      int original_move_count= game_logic::get_edge_num(moves);
      Stuck_board::stuck_board_prune(state, comp_type, moves);
      int pruned_move_count= game_logic::get_edge_num(moves);
      if(original_move_count > pruned_move_count) {
        stats.on_stuck_board_pruned(original_move_count - pruned_move_count);
      }
    }
    Board_isomorphic::filter_moves(state, moves);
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
    if(alpha < beta) {
      Ordered_moves ordered= Order_move::get_deg3012_moves(state, moves);
      auto process_moves= [&](edge_t current_moves) {
        while(current_moves) {
          int move= game_logic::pop_lsb(current_moves);
          evaluate_move(move);
          if(alpha >= beta) {
            stats.on_ab_cutoff(move_index, depth);
            return true;
          }
        }
        return false;
      };
      if(!process_moves(ordered.deg3_mask)) {
        if(!process_moves(ordered.deg1_mask | ordered.deg0_mask)) { process_moves(ordered.deg2_mask); }
      }
    }
    // 移除 Write_TT 邏輯與 TT insert
    return best_value;
  }
  std::vector<int> extract_pv(Game_state state, int root_best_move) {
    std::vector<int> pv;
    if(root_best_move == -1 || root_best_move == 255) { return pv; }
    // 無 TT 輔助，僅能回傳根節點最佳步
    pv.push_back(root_best_move);
    return pv;
  }
public:
  Negamax_no_tt(int depth= 24): max_depth(depth) {}
  const Tracker& get_stats() const { return stats; }
  // 移除 TT Disk API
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
