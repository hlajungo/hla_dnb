#pragma once
#include "hla_dnb/ai/ai_config.hpp"
#include "hla_dnb/ai/ai_global.hpp"
#include "hla_dnb/core/position.hpp"
#include "hla_dnb/eval/board_isomorphic.hpp"
#include "hla_dnb/eval/order_move.hpp"
#include "hla_dnb/monitor/dummy_stats.hpp"
#include "hla_dnb/tt/tt.hpp"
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
class Negamax_tt {
private:
  Tracker stats;
  tt::TT<TT_CAPACITY, Tracker> tt_table;
  // 定時器中斷機制：由外部 Watchdog 控制的輕量級旗標
  std::atomic<bool> global_stop{ false };
  bool use_time_limit= false;
  bool use_node_clock_check= false;
  uint64_t node_check_counter= 0;
  std::chrono::steady_clock::time_point end_time;
  int negamax(core::Position state, int depth, int alpha, int beta) {
    // 極低成本的原子讀取，取代笨重的時鐘呼叫
    if(use_node_clock_check && ((++node_check_counter & 2047ULL) == 0)) {
      if(std::chrono::steady_clock::now() >= end_time) {
        global_stop.store(true, std::memory_order_relaxed);
      }
    }
    if(global_stop.load(std::memory_order_relaxed)) { throw Timeout_exception(); }
    stats.on_node_visit(depth);
    stats.on_unique_state_seen(state.edges);
    if(state.is_terminal() || depth <= 0) {
      stats.on_leaf_node();
      return 0;
    }
    tt::TT_out out_data;
    int tt_best_move= 255;
    auto canonical_info= tt::TT_isomorphic::get_canonical_info(state);
    if(tt_table.lookup(canonical_info.canonical_state, out_data, &this->stats)) {
      if(out_data.depth >= depth) {
        stats.on_tt_useful_hit();
        if(out_data.bound == tt::Bound::EXACT) return out_data.value;
        if(out_data.bound == tt::Bound::LOWER) {
          alpha= std::max(alpha, static_cast<int>(out_data.value));
        }
        if(out_data.bound == tt::Bound::UPPER) {
          beta= std::min(beta, static_cast<int>(out_data.value));
        }
        if(alpha >= beta) return out_data.value;
      }
      if(out_data.best_move != 255) {
        tt_best_move= canonical_info.inverse_map
                          ? canonical_info.inverse_map[out_data.best_move]
                          : out_data.best_move;
      }
    }
    int original_alpha= alpha;
    stats.on_interior_node(depth);
    core::edge_t legal_move_mask= state.get_legal_moves();
    if(!legal_move_mask) return 0;
    eval::Board_isomorphic::filter_moves(state, legal_move_mask);
    int best_value= -INF;
    int best_move_in_node= 255;
    int move_index= 0;
    auto evaluate_move= [&](int target_move) {
      move_index++;
      stats.on_move_evaluated(depth);
      core::Position next_state= state;
      int point_gained= next_state.make_move(target_move);
      int val;
      if(point_gained > 0) {
        val= point_gained +
             negamax(next_state, depth - 1, alpha - point_gained, beta - point_gained);
      } else {
        val= point_gained -
             negamax(next_state, depth - 1, -beta + point_gained, -alpha + point_gained);
      }
      if(val > best_value) {
        best_value= val;
        best_move_in_node= target_move;
      }
      if(best_value > alpha) { alpha= best_value; }
    };
    if(tt_best_move != 255 && core::Position::test_bit(legal_move_mask, tt_best_move)) {
      evaluate_move(tt_best_move);
      core::Position::clear_bit(legal_move_mask, tt_best_move);
      if(alpha >= beta) {
        stats.on_ab_cutoff(move_index, depth);
        goto Write_TT;
      }
    }
    if(alpha < beta) {
      eval::Ordered_moves2 ordered= eval::get_deg3012_moves(state, legal_move_mask);
      auto process_move_group= [&](core::edge_t current_move_mask) {
        while(current_move_mask) {
          int pop_move= core::Position::pop_lsb(current_move_mask);
          evaluate_move(pop_move);
          if(alpha >= beta) {
            stats.on_ab_cutoff(move_index, depth);
            return true;
          }
        }
        return false;
      };
      if(!process_move_group(ordered.deg3_mask)) {
        if(!process_move_group(ordered.deg1_inner_mask)) {
          if(!process_move_group(ordered.deg1_outer_mask)) {
            if(!process_move_group(ordered.deg0_inner_mask)) {
              if(!process_move_group(ordered.deg0_outer_mask)) {
                process_move_group(ordered.deg2_mask);
              }
            }
          }
        }
      }
    }
Write_TT:
    tt::TT_out new_tt;
    new_tt.value= static_cast<int16_t>(best_value);
    new_tt.depth= static_cast<int8_t>(depth);
    new_tt.best_move=
        static_cast<uint8_t>((best_move_in_node != 255 && canonical_info.forward_map)
                                 ? canonical_info.forward_map[best_move_in_node]
                                 : best_move_in_node);
    if(best_value <= original_alpha) {
      new_tt.bound= tt::Bound::UPPER;
    } else if(best_value >= beta) {
      new_tt.bound= tt::Bound::LOWER;
    } else {
      new_tt.bound= tt::Bound::EXACT;
    }
    stats.on_tt_write(
        canonical_info.canonical_state.edges, static_cast<int>(new_tt.bound), best_value);
    tt_table.insert(canonical_info.canonical_state, new_tt);
    return best_value;
  }
  std::vector<int> extract_pv(core::Position state, int root_best_move, int depth_limit) {
    std::vector<int> pv_path;
    if(root_best_move == -1 || root_best_move == 255) { return pv_path; }
    int current_depth= depth_limit;
    int current_move= root_best_move;
    while(current_depth > 0 && !state.is_terminal()) {
      if(global_stop.load(std::memory_order_relaxed)) { throw Timeout_exception(); }
      pv_path.push_back(current_move);
      // 必須在這裡踏出這一步，並扣除深度！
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
  Negamax_tt(): tt_table(&stats) {}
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
    if(!root_move_mask) {
      stats.on_search_end();
      return result_data;
    }
    eval::Board_isomorphic::filter_moves(root_state, root_move_mask);
    global_stop.store(false, std::memory_order_relaxed);
    // Watchdog 執行緒管理變數
    std::atomic<bool> search_finished{ false };
    std::mutex cv_m;
    std::condition_variable cv;
    std::thread watchdog;
    if(use_time_limit) {
      watchdog= std::thread([&]() {
        std::unique_lock<std::mutex> lk(cv_m);
        // 如果時間到了，或者收到結束通知，就會脫離 wait
        if(!cv.wait_until(lk, end_time,
               [&] { return search_finished.load(std::memory_order_relaxed); })) {
          global_stop.store(true, std::memory_order_relaxed); // 超時，直接拔掉搜尋的管子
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
      while(loop_mask) {
        if(use_node_clock_check && std::chrono::steady_clock::now() >= end_time) {
          global_stop.store(true, std::memory_order_relaxed);
        }
        if(global_stop.load(std::memory_order_relaxed)) { throw Timeout_exception(); }
        int target_move= core::Position::pop_lsb(loop_mask);
        move_index++;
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
          break;
        }
      }
      // 正常結束：通知看門狗不用等了
      search_finished.store(true, std::memory_order_relaxed);
      cv.notify_all();
      if(watchdog.joinable()) watchdog.join();
      eval::Board_isomorphic::restore_scores(root_state, result_data.all_move_scores, INF);
      stats.on_search_end();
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
      }
      return result_data;
    } catch(...) {
      // 異常/超時中斷：立刻清理看門狗，避免執行緒洩漏
      search_finished.store(true, std::memory_order_relaxed);
      cv.notify_all();
      if(watchdog.joinable()) watchdog.join();
      throw; // 再次拋出，交由你的 `position_time_estimate.cpp` 外層攔截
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
