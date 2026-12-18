#pragma once
#include "../Game_state.hpp"
#include "../Monitor_stats.hpp"
#include "../Order_move2.hpp"
#include "../Stuckboard.hpp.bak"
#include "../Subboard_isomorphic.hpp"
#include "../TT_isomorphic.hpp"
#include "../TT_par.hpp"
#include "ai_global.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <random>
#include <string>
#include <thread>
#include <vector>
constexpr int STUCK_BOARD_THRESHOLD= 20;
template<typename Tracker= Dummy_stats> class Negamax_tt_stuckboard_par {
private:
  int max_depth;
  Tracker stats;
  TT_par<Tracker> tt;
  bool use_time_limit= false;
  std::chrono::steady_clock::time_point end_time;
  int num_threads;
  std::atomic<bool> global_stop{ false };
  inline void check_time(uint64_t& local_counter) {
    if(global_stop.load(std::memory_order_relaxed)) { throw Timeout_exception(); }
    if(use_time_limit && (++local_counter & 4095) == 0) {
      if(std::chrono::steady_clock::now() >= end_time) {
        global_stop.store(true, std::memory_order_relaxed);
        throw Timeout_exception();
      }
    }
  }
  int negamax(Game_state state, int depth, int alpha, int beta, Tracker* current_stats,
      uint64_t& local_counter) {
    check_time(local_counter);
    current_stats->on_node_visit(depth);
    if(game_logic::is_terminal(state)) {
      current_stats->on_leaf_node();
      return 0;
    }
    if(depth <= 0) {
      current_stats->on_leaf_node();
      return 0;
    }
    TT_out tt_res;
    int tt_best_move= 255;
    auto c_info= TT_isomorphic::get_canonical_info(state);
    if(tt.lookup(c_info.canonical_state, tt_res, current_stats)) {
      if(tt_res.depth >= depth) {
        current_stats->on_tt_useful_hit();
        if(tt_res.bound == Bound::EXACT) {
          return tt_res.value;
        } else if(tt_res.bound == Bound::LOWER) {
          alpha= std::max(alpha, static_cast<int>(tt_res.value));
        } else if(tt_res.bound == Bound::UPPER) {
          beta= std::min(beta, static_cast<int>(tt_res.value));
        }
        if(alpha >= beta) { return tt_res.value; }
      }
      if(tt_res.best_move != 255) {
        tt_best_move=
            c_info.inverse_map ? c_info.inverse_map[tt_res.best_move] : tt_res.best_move;
      }
    }
    int original_alpha= alpha;
    current_stats->on_interior_node(depth);
    edge_t moves= game_logic::get_legal_moves(state);
    int num_empty_edges= game_logic::get_edge_num(moves);
    if(num_empty_edges <= STUCK_BOARD_THRESHOLD) {
      current_stats->on_stuck_board_check();
      auto [comp_type, macro_chains]= Stuck_board::extract_macro_chains(state, moves);
      if(Stuck_board::is_stuck_board(state)) {
        current_stats->on_stuck_board_detected();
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
      Stuck_board::stuck_board_prune(state, comp_type, moves);
      int pruned_move_count= game_logic::get_edge_num(moves);
      if(original_move_count > pruned_move_count) {
        current_stats->on_stuck_board_pruned(original_move_count - pruned_move_count);
      }
    }
    Subboard_isomorphic::filter_moves(moves);
    int best_value= -INF;
    int best_move_in_node= 255;
    int move_index= 0;
    auto evaluate_move= [&](int move) {
      move_index++;
      current_stats->on_move_evaluated(depth);
      Game_state next_state= state;
      int points_gained= game_logic::make_move(next_state, move);
      int val;
      if(points_gained > 0) {
        val= points_gained + negamax(next_state, depth, alpha - points_gained,
                                 beta - points_gained, current_stats, local_counter);
      } else {
        val= points_gained - negamax(next_state, depth - 1, -beta + points_gained,
                                 -alpha + points_gained, current_stats, local_counter);
      }
      if(val > best_value) {
        best_value= val;
        best_move_in_node= move;
      }
      if(best_value > alpha) { alpha= best_value; }
    };
    if(tt_best_move != 255 && game_logic::test_bit(moves, tt_best_move)) {
      evaluate_move(tt_best_move);
      game_logic::clear_bit(moves, tt_best_move);
      if(alpha >= beta) {
        current_stats->on_ab_cutoff(move_index, depth);
        goto Write_TT;
      }
    }
    if(alpha < beta) {
      Ordered_moves2 ordered= Order_move2::get_deg3012_moves(state, moves);
      auto process_moves= [&](edge_t current_moves) {
        while(current_moves) {
          int move= game_logic::pop_lsb(current_moves);
          evaluate_move(move);
          if(alpha >= beta) {
            current_stats->on_ab_cutoff(move_index, depth);
            return true;
          }
        }
        return false;
      };
      // 優先序：得分 -> 內部安全步 -> 外部安全步 -> 送分
      if(!process_moves(ordered.deg3_mask)) {
        if(!process_moves(ordered.deg1_inner_mask)) {
          if(!process_moves(ordered.deg1_outer_mask)) {
            if(!process_moves(ordered.deg0_inner_mask)) {
              if(!process_moves(ordered.deg0_outer_mask)) {
                process_moves(ordered.deg2_mask);
              }
            }
          }
        }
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
    if(best_value <= original_alpha) {
      new_tt.bound= Bound::UPPER;
    } else if(best_value >= beta) {
      new_tt.bound= Bound::LOWER;
    } else {
      new_tt.bound= Bound::EXACT;
    }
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
  Negamax_tt_stuckboard_par(int depth= 24, size_t tt_capacity= 1 << 24, int threads= 4)
      : max_depth(depth), tt(tt_capacity), num_threads(threads) {}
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
    if(move_size <= STUCK_BOARD_THRESHOLD) {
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
    edge_t original_moves= moves;
    Subboard_isomorphic::filter_moves(moves);
    global_stop.store(false, std::memory_order_relaxed);
    std::vector<std::thread> helpers;
    for(int t= 1; t < num_threads; ++t) {
      helpers.emplace_back([this, root_state, depth_limit, t, moves]() {
        Tracker local_stats;
        uint64_t local_counter= 0;
        try {
          std::vector<int> move_list;
          edge_t temp_moves= moves;
          while(temp_moves) { move_list.push_back(game_logic::pop_lsb(temp_moves)); }
          std::mt19937 rng(std::random_device{}() + t);
          std::shuffle(move_list.begin(), move_list.end(), rng);
          for(int move: move_list) {
            if(global_stop.load(std::memory_order_relaxed)) break;
            Game_state next_state= root_state;
            int points_gained= game_logic::make_move(next_state, move);
            if(points_gained > 0) {
              negamax(next_state, depth_limit, -INF, INF, &local_stats, local_counter);
            } else {
              negamax(
                  next_state, depth_limit - 1, -INF, INF, &local_stats, local_counter);
            }
          }
        } catch(const Timeout_exception&) {}
      });
    }
    int best_move= -1;
    int best_value= -INF;
    int alpha= -INF;
    int beta= INF;
    int move_index= 0;
    uint64_t main_counter= 0;
    try {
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
                                   current_beta - points_gained, &stats, main_counter);
        } else {
          val= points_gained - negamax(next_state, depth_limit - 1,
                                   -current_beta + points_gained,
                                   -current_alpha + points_gained, &stats, main_counter);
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
    } catch(...) {
      global_stop.store(true, std::memory_order_relaxed);
      for(auto& th: helpers) {
        if(th.joinable()) th.join();
      }
      throw;
    }
    global_stop.store(true, std::memory_order_relaxed);
    for(auto& th: helpers) {
      if(th.joinable()) th.join();
    }
    Subboard_isomorphic::restore(result, original_moves);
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
    global_stop.store(false, std::memory_order_relaxed);
  }
  void clear_time_limit() {
    use_time_limit= false;
    global_stop.store(false, std::memory_order_relaxed);
  }
};
