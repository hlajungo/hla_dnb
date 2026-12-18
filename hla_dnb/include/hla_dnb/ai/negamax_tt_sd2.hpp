#pragma once
#include "hla_dnb/ai/ai_config.hpp"
#include "hla_dnb/ai/ai_global.hpp"
#include "hla_dnb/core/position.hpp"
#include "hla_dnb/eval/board_isomorphic.hpp"
#include "hla_dnb/eval/sd2_eval.hpp"
#include "hla_dnb/eval/order_move.hpp"
#include "hla_dnb/monitor/dummy_stats.hpp"
#include "hla_dnb/trace/trace_tree.hpp"
#include "hla_dnb/tt/tt.hpp"
#include "hla_dnb/tt/tt_global.hpp"
#include "hla_dnb/tt/tt_isomorphic.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>
namespace hla_dnb::ai {
template<size_t TT_CAPACITY= 1 << 24, typename Tracker= monitor::Dummy_stats>
class Negamax_tt_sd2 {
private:
  Tracker stats;
  tt::TT<TT_CAPACITY, Tracker> tt_table;
  // 看門狗計時機制
  std::atomic<bool> global_stop{ false };
  bool use_time_limit= false;
  bool use_node_clock_check= false;
  uint64_t node_check_counter= 0;
  std::chrono::steady_clock::time_point end_time;
  int negamax(core::Position state, int depth, int alpha, int beta) {
    core::edge_t actual_board= state.edges;
    core::edge_t visit_id= stats.on_tree_node_enter(actual_board);
    if(use_node_clock_check && ((++node_check_counter & 2047ULL) == 0)) {
      if(std::chrono::steady_clock::now() >= end_time) {
        global_stop.store(true, std::memory_order_relaxed);
      }
    }
    if(global_stop.load(std::memory_order_relaxed)) {
      stats.on_tree_node_exit(
          actual_board, visit_id, trace::Visited_status::TIMEOUT, tt::Bound::UPPER, -INF);
      throw Timeout_exception();
    }
    stats.on_node_visit(depth);
    stats.on_unique_state_seen(actual_board);
    if(state.is_terminal()) {
      stats.on_leaf_node();
      stats.on_tree_node_exit(actual_board, visit_id,
          trace::Visited_status::LEAF_TERMINAL, tt::Bound::EXACT, 0);
      return 0;
    }
    if(depth <= 0) {
      stats.on_leaf_node();
      stats.on_tree_node_exit(actual_board, visit_id,
          trace::Visited_status::LEAF_DEPTH_ZERO, tt::Bound::EXACT, 0);
      return 0;
    }
    tt::TT_out out_data;
    int tt_best_move= 255;
    auto canonical_info= tt::TT_isomorphic::get_canonical_info(state);
    core::edge_t c_board= canonical_info.canonical_state.edges;
    // 1. TT 攔截
    if(tt_table.lookup(canonical_info.canonical_state, out_data, &this->stats)) {
      if(out_data.depth >= depth) {
        stats.on_tt_useful_hit();
        if(out_data.bound == tt::Bound::EXACT) {
          stats.on_tree_node_exit(actual_board, visit_id,
              trace::Visited_status::TT_HIT_EXACT, tt::Bound::EXACT, out_data.value);
          return out_data.value;
        }
        if(out_data.bound == tt::Bound::LOWER) {
          alpha= std::max(alpha, static_cast<int>(out_data.value));
          if(alpha >= beta) {
            stats.on_tree_node_exit(actual_board, visit_id,
                trace::Visited_status::TT_HIT_ALPHA_CUTOFF, tt::Bound::LOWER,
                out_data.value);
            return out_data.value;
          }
        }
        if(out_data.bound == tt::Bound::UPPER) {
          beta= std::min(beta, static_cast<int>(out_data.value));
          if(alpha >= beta) {
            stats.on_tree_node_exit(actual_board, visit_id,
                trace::Visited_status::TT_HIT_BETA_CUTOFF, tt::Bound::UPPER,
                out_data.value);
            return out_data.value;
          }
        }
      }
      if(out_data.best_move != 255) {
        tt_best_move= canonical_info.inverse_map
                          ? canonical_info.inverse_map[out_data.best_move]
                          : out_data.best_move;
      }
    }
    // 2. SD2 殘局拓撲求解攔截
    auto subboards= eval::Sd2_eval::get_subboards(state);
    int sd2_raw_score= eval::Sd2_eval::calculate_final_score(subboards);
    if(sd2_raw_score != -INF) {
      int exact_score= -sd2_raw_score;
      tt::TT_out sd2_tt;
      sd2_tt.value= static_cast<int16_t>(exact_score);
      sd2_tt.depth= static_cast<int8_t>(depth);
      sd2_tt.best_move= 255;
      sd2_tt.bound= tt::Bound::EXACT;
      stats.on_tt_write(c_board, static_cast<int>(tt::Bound::EXACT), exact_score);
      tt_table.insert(canonical_info.canonical_state, sd2_tt);
      stats.on_tree_node_exit(actual_board, visit_id, trace::Visited_status::SD2_SOLVED,
          tt::Bound::EXACT, exact_score);
      return exact_score;
    }
    // 3. SD2 剪枝與盤面縮減
    auto prune_res= eval::Sd2_eval::sd2_prune(state, subboards);
    const core::Position& search_state= prune_res.pruned_state;
    const int pruned_points= prune_res.pruned_points;
    const bool state_modified= prune_res.state_modified;
    if(state_modified) {
      if(search_state.is_terminal()) {
        int exact_score= pruned_points;
        tt::TT_out sd2_tt;
        sd2_tt.value= static_cast<int16_t>(exact_score);
        sd2_tt.depth= static_cast<int8_t>(depth);
        sd2_tt.best_move= 255;
        sd2_tt.bound= tt::Bound::EXACT;
        stats.on_tt_write(c_board, static_cast<int>(tt::Bound::EXACT), exact_score);
        tt_table.insert(canonical_info.canonical_state, sd2_tt);
        stats.on_tree_node_exit(actual_board, visit_id, trace::Visited_status::SD2_SOLVED,
            tt::Bound::EXACT, exact_score);
        return exact_score;
      }
      int pruned_sd2_score= eval::Sd2_eval::evaluate_score(search_state);
      if(pruned_sd2_score != -INF) {
        int exact_score= pruned_points - pruned_sd2_score;
        tt::TT_out sd2_tt;
        sd2_tt.value= static_cast<int16_t>(exact_score);
        sd2_tt.depth= static_cast<int8_t>(depth);
        sd2_tt.best_move= 255;
        sd2_tt.bound= tt::Bound::EXACT;
        stats.on_tt_write(c_board, static_cast<int>(tt::Bound::EXACT), exact_score);
        tt_table.insert(canonical_info.canonical_state, sd2_tt);
        stats.on_tree_node_exit(actual_board, visit_id, trace::Visited_status::SD2_SOLVED,
            tt::Bound::EXACT, exact_score);
        return exact_score;
      }
    }
    int original_alpha= alpha;
    int search_alpha= alpha - pruned_points;
    int search_beta= beta - pruned_points;
    stats.on_interior_node(depth);
    core::edge_t legal_move_mask= prune_res.search_move_mask;
    if(!legal_move_mask) {
      stats.on_tree_node_exit(actual_board, visit_id,
          trace::Visited_status::ERROR_EMPTY_LEGAL_MASK, tt::Bound::EXACT, 0);
      return 0;
    }
    // 取得該盤面的細分同構剪枝遮罩
    eval::Isomorphic_prune_masks iso_masks=
        eval::Board_isomorphic::filter_moves_detailed(search_state, legal_move_mask);
    if(!legal_move_mask) {
      stats.on_tree_node_exit(actual_board, visit_id,
          trace::Visited_status::ERROR_FILTER_MOVES_EMPTY, tt::Bound::EXACT, 0);
      return 0;
    }
    core::edge_t post_iso_legal_mask= legal_move_mask;
    core::edge_t evaluated_mask= 0;
    trace::Visited_status exit_status= trace::Visited_status::SEARCH_COMPLETED;
    int best_value= -INF;
    int best_move_in_node= 255;
    int move_index= 0;
    auto evaluate_move= [&](int target_move) {
      move_index++;
      core::Position::set_bit(evaluated_mask, target_move);
      stats.on_move_evaluated(depth);
      core::Position next_state= search_state;
      int point_gained= next_state.make_move(target_move);
      int val;
      if(point_gained > 0) {
        val= point_gained +
             negamax(next_state, depth - 1, search_alpha - point_gained,
                 search_beta - point_gained);
      } else {
        val= point_gained -
             negamax(next_state, depth - 1, -search_beta + point_gained,
                 -search_alpha + point_gained);
      }
      if(val > best_value) {
        best_value= val;
        best_move_in_node= target_move;
      }
      if(best_value > search_alpha) { search_alpha= best_value; }
    };
    if(!state_modified && tt_best_move != 255 &&
        core::Position::test_bit(legal_move_mask, tt_best_move)) {
      evaluate_move(tt_best_move);
      core::Position::clear_bit(legal_move_mask, tt_best_move);
      if(search_alpha >= search_beta) {
        stats.on_ab_cutoff(move_index, depth);
        exit_status= trace::Visited_status::CUTOFF_BY_TT_MOVE;
        goto Write_TT;
      }
    }
    if(search_alpha < search_beta) {
      eval::Ordered_moves2 ordered= eval::get_deg3012_moves(search_state, legal_move_mask);
      auto process_move_group= [&](core::edge_t current_move_mask,
                                   trace::Visited_status cutoff_reason) {
        while(current_move_mask) {
          int pop_move= core::Position::pop_lsb(current_move_mask);
          evaluate_move(pop_move);
          if(search_alpha >= search_beta) {
            stats.on_ab_cutoff(move_index, depth);
            exit_status= cutoff_reason;
            return true;
          }
        }
        return false;
      };
      if(!process_move_group(ordered.deg3_mask, trace::Visited_status::CUTOFF_BY_DEG3)) {
        if(!process_move_group(
               ordered.deg1_inner_mask, trace::Visited_status::CUTOFF_BY_DEG1_INNER)) {
          if(!process_move_group(
                 ordered.deg1_outer_mask, trace::Visited_status::CUTOFF_BY_DEG1_OUTER)) {
            if(!process_move_group(ordered.deg0_inner_mask,
                   trace::Visited_status::CUTOFF_BY_DEG0_INNER)) {
              if(!process_move_group(ordered.deg0_outer_mask,
                     trace::Visited_status::CUTOFF_BY_DEG0_OUTER)) {
                process_move_group(
                    ordered.deg2_mask, trace::Visited_status::CUTOFF_BY_DEG2);
              }
            }
          }
        }
      }
    }
Write_TT:
    int total_value= pruned_points + best_value;
    core::edge_t ab_unexplored_mask= post_iso_legal_mask & (~evaluated_mask);
    stats.on_tree_node_masks(actual_board, iso_masks, evaluated_mask, ab_unexplored_mask);
    tt::TT_out new_tt;
    new_tt.value= static_cast<int16_t>(total_value);
    new_tt.depth= static_cast<int8_t>(depth);
    new_tt.best_move= static_cast<uint8_t>(
        (!state_modified && best_move_in_node != 255)
            ? (canonical_info.forward_map ? canonical_info.forward_map[best_move_in_node]
                                          : best_move_in_node)
            : 255);
    if(total_value <= original_alpha) {
      new_tt.bound= tt::Bound::UPPER;
    } else if(total_value >= beta) {
      new_tt.bound= tt::Bound::LOWER;
    } else {
      new_tt.bound= tt::Bound::EXACT;
    }
    stats.on_tt_write(c_board, static_cast<int>(new_tt.bound), total_value);
    tt_table.insert(canonical_info.canonical_state, new_tt);
    stats.on_tree_node_exit(
        actual_board, visit_id, exit_status, new_tt.bound, total_value);
    return total_value;
  }
  std::vector<int> extract_pv(core::Position state, int root_best_move, int depth_limit) {
    std::vector<int> pv_path;
    if(root_best_move == -1 || root_best_move == 255) { return pv_path; }
    int current_depth= depth_limit;
    int current_move= root_best_move;
    while(current_depth > 0 && !state.is_terminal()) {
      if(global_stop.load(std::memory_order_relaxed)) { throw Timeout_exception(); }
      pv_path.push_back(current_move);
      state.make_move(current_move);
      current_depth--;
      if(current_depth <= 0 || state.is_terminal()) break;
      auto canonical_info= tt::TT_isomorphic::get_canonical_info(state);
      tt::TT_out out_data;
      if(tt_table.lookup(canonical_info.canonical_state, out_data, nullptr) &&
          out_data.best_move != 255) {
        current_move= canonical_info.inverse_map
                          ? canonical_info.inverse_map[out_data.best_move]
                          : out_data.best_move;
        continue;
      }
      core::edge_t legal_move_mask= state.get_legal_moves();
      if(!legal_move_mask) break;
      int best_fallback_move= -1;
      int best_fallback_value= -INF;
      int alpha= -INF;
      int beta= INF;
      while(legal_move_mask) {
        int next_move= core::Position::pop_lsb(legal_move_mask);
        core::Position next_state= state;
        int pt_gain= next_state.make_move(next_move);
        int val;
        if(pt_gain > 0) {
          val= pt_gain +
               negamax(next_state, current_depth - 1, alpha - pt_gain, beta - pt_gain);
        } else {
          val= pt_gain -
               negamax(next_state, current_depth - 1, -beta + pt_gain, -alpha + pt_gain);
        }
        if(val > best_fallback_value) {
          best_fallback_value= val;
          best_fallback_move= next_move;
        }
        if(val > alpha) { alpha= val; }
        if(alpha >= beta) { break; }
      }
      current_move= best_fallback_move;
      if(current_move == -1) break;
    }
    return pv_path;
  }
public:
  Negamax_tt_sd2(): tt_table(&stats) {}
  Tracker& get_stats() { return stats; }
  const Tracker& get_stats() const { return stats; }
  bool save_tt_to_disk(const std::string& filename) const {
    return tt_table.save_to_disk(filename);
  }
  bool load_tt_from_disk(const std::string& filename) {
    return tt_table.load_from_disk(filename);
  }
  Search_result get_search_result(const core::Position& root_state, int depth_limit,
      bool find_all_score= false, bool extract_path= true) {
    Search_result result_data;
    result_data.best_move= -1;
    result_data.best_score= -INF;
    result_data.all_move_scores.assign(core::NUM_EDGES, -INF);
    core::edge_t root_move_mask= root_state.get_legal_moves();
    int move_size= core::Position::get_edge_num(root_move_mask);
    stats.on_search_start(depth_limit, move_size);
    core::edge_t root_actual_board= root_state.edges;
    core::edge_t root_visit_id= stats.on_tree_node_enter(root_actual_board);
    if(!root_move_mask) {
      stats.on_tree_node_exit(root_actual_board, root_visit_id,
          trace::Visited_status::LEAF_TERMINAL, tt::Bound::EXACT, 0);
      stats.on_search_end();
      return result_data;
    }
    eval::Isomorphic_prune_masks root_iso_masks=
        eval::Board_isomorphic::filter_moves_detailed(root_state, root_move_mask);
    core::edge_t root_post_iso_mask= root_move_mask;
    core::edge_t root_evaluated_mask= 0;
    global_stop.store(false, std::memory_order_relaxed);
    // Watchdog 控制
    std::atomic<bool> search_finished{ false };
    std::mutex cv_m;
    std::condition_variable cv;
    std::thread watchdog;
    if(use_time_limit) {
      watchdog= std::thread([&]() {
        std::unique_lock<std::mutex> lk(cv_m);
        if(!cv.wait_until(lk, end_time,
               [&] { return search_finished.load(std::memory_order_relaxed); })) {
          global_stop.store(true, std::memory_order_relaxed);
        }
      });
    }
    try {
      int best_move= -1;
      int best_value= -INF;
      int root_alpha= -INF;
      int root_beta= INF;
      int move_index= 0;
      core::edge_t loop_mask= root_move_mask;
      trace::Visited_status root_exit_status= trace::Visited_status::SEARCH_COMPLETED;
      tt::Bound root_bound= tt::Bound::EXACT;
      while(loop_mask) {
        if(use_node_clock_check && std::chrono::steady_clock::now() >= end_time) {
          global_stop.store(true, std::memory_order_relaxed);
        }
        if(global_stop.load(std::memory_order_relaxed)) { throw Timeout_exception(); }
        int target_move= core::Position::pop_lsb(loop_mask);
        move_index++;
        core::Position::set_bit(root_evaluated_mask, target_move);
        core::Position next_state= root_state;
        int pt_gain= next_state.make_move(target_move);
        int val;
        int current_alpha= find_all_score ? -INF : root_alpha;
        int current_beta= find_all_score ? INF : root_beta;
        if(pt_gain > 0) {
          val= pt_gain + negamax(next_state, depth_limit - 1, current_alpha - pt_gain,
                             current_beta - pt_gain);
        } else {
          val= pt_gain - negamax(next_state, depth_limit - 1, -current_beta + pt_gain,
                             -current_alpha + pt_gain);
        }
        result_data.all_move_scores[target_move]= val;
        if(val > best_value) {
          best_value= val;
          best_move= target_move;
        }
        if(!find_all_score && val > root_alpha) { root_alpha= val; }
        if(root_alpha >= root_beta) {
          stats.on_ab_cutoff(move_index, depth_limit);
          root_exit_status= trace::Visited_status::CUTOFF_BY_DEG0_INNER;
          root_bound= tt::Bound::LOWER;
          break;
        }
      }
      core::edge_t root_unexplored= root_post_iso_mask & (~root_evaluated_mask);
      stats.on_tree_node_masks(
          root_actual_board, root_iso_masks, root_evaluated_mask, root_unexplored);
      stats.on_tree_node_exit(
          root_actual_board, root_visit_id, root_exit_status, root_bound, best_value);
      // 正常結束清理
      search_finished.store(true, std::memory_order_relaxed);
      cv.notify_all();
      if(watchdog.joinable()) watchdog.join();
      eval::Board_isomorphic::restore_scores(
          root_state, result_data.all_move_scores, INF);
      if(best_move != -1 && result_data.all_move_scores[best_move] == -INF) {
        for(int i= 0; i < core::NUM_EDGES; ++i) {
          if(result_data.all_move_scores[i] == best_value) {
            best_move= i;
            break;
          }
        }
      }
      result_data.best_move= best_move;
      result_data.best_score= best_value;
      if(extract_path) {
        result_data.best_path= extract_pv(root_state, best_move, depth_limit);
        stats.on_tree_pv_extracted(root_state, result_data.best_path);
      }
      stats.on_search_end();
      return result_data;
    } catch(...) {
      search_finished.store(true, std::memory_order_relaxed);
      cv.notify_all();
      if(watchdog.joinable()) watchdog.join();
      throw;
    }
  }
  void set_time_limit(int seconds) {
    end_time= std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    use_time_limit= true;
  }
  void clear_time_limit() { use_time_limit= false; }
  void set_deadline(std::chrono::steady_clock::time_point deadline) {
    end_time= deadline;
    use_node_clock_check= true;
    node_check_counter= 0;
  }
  void clear_deadline() {
    use_node_clock_check= false;
    global_stop.store(false, std::memory_order_relaxed);
  }
};
} // namespace hla_dnb::ai
