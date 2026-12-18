#pragma once
#include "../Fixed_vector.hpp"
#include "../Game_state.hpp"
#include "../Monitor_stats.hpp"
#include "../Order_move2.hpp"
#include "../Stuckboard.hpp"
#include "../Subboard_isomorphic.hpp"
#include "../TT_subboard_par.hpp"
#include "../subboard.hpp"
#include "Async_logger.hpp"
#include "ai_global.hpp"
#include <algorithm>
#include <atomic>
#include <random>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>
#define BUFFER_CAPACITY 8192
template<typename Tracker= Dummy_stats> class Negamax_TT_subboard_Stuckboard_par {
private:
  using TT= TT_subboard_par<Tracker>;
  int max_depth;
  Tracker stats;
  TT tt;
  int num_threads;
  std::atomic<bool> global_stop{ false };
  // logger
  Async_logger logger{ "solver_verification_data.jsonl" };
  // 封裝寫入邏輯的輔助函數
  void record_node(const Game_state& state, int depth, int score, int bound) {
    thread_local std::vector<Binary_record> local_buffer;
    local_buffer.push_back({ state, score, depth, bound });
    if(local_buffer.size() >= BUFFER_CAPACITY) {
      logger.push_batch(local_buffer);
      // std::move 在 push_batch 內部發生，所以此處不需手動 clear
    }
  }
  int negamax(Game_state state, int depth, int alpha, int beta) {
    int current_empty_edges= game_logic::get_empty_edge_num(state.edges);
    stats.on_node_visit(current_empty_edges);
    stats.on_unique_state_seen(state.edges);
    if(game_logic::is_terminal(state)) {
      this->stats.on_leaf_node();
      record_node(state, depth, 0, static_cast<int>(Bound::EXACT));
      return 0;
    }
    if(depth <= 0) {
      this->stats.on_leaf_node();
      record_node(state, depth, 0, static_cast<int>(Bound::EXACT));
      return 0;
    }
    // 1. 萃取子棋局
    Fixed_vector<edge_t, MAX_SUBBOARD> raw_comps= subboard::get_comps(state);
    Fixed_vector<Subboard_context, MAX_SUBBOARD> sub_ctxs;
    for(edge_t c: raw_comps) {
      edge_t clean= (~c) & game_logic::VALID_EDGES_MASK;
      if(!clean) continue;
      edge_t canon= subboard::get_canonical_component(c);
      sub_ctxs.push_back({ c, clean, canon });
    }
    TT_out tt_res;
    int tt_best_move= 255;
    // 2. 傳入 sub_ctxs 進行 TT 查找
    if(tt.lookup(sub_ctxs, tt_res, &this->stats)) {
      if(tt_res.depth >= depth) {
        this->stats.on_tt_useful_hit();
        if(tt_res.bound == Bound::EXACT) {
          record_node(state, depth, tt_res.value, static_cast<int>(tt_res.bound));
          return tt_res.value;
        } else if(tt_res.bound == Bound::LOWER) {
          alpha= std::max(alpha, static_cast<int>(tt_res.value));
        } else if(tt_res.bound == Bound::UPPER) {
          beta= std::min(beta, static_cast<int>(tt_res.value));
        }
        if(alpha >= beta) {
          record_node(state, depth, tt_res.value, static_cast<int>(tt_res.bound));
          return tt_res.value;
        }
      }
      if(tt_res.best_move != 255) { tt_best_move= tt_res.best_move; }
    }
    int original_alpha= alpha;
    this->stats.on_interior_node(current_empty_edges);
    edge_t moves= game_logic::get_legal_moves(state);
    // 3. Stuckboard 終局處理
    if(current_empty_edges <= STUCK_BOARD_THRESHOLD) {
      this->stats.on_stuck_board_check();
      auto [comp_type, macro_chains]= Stuck_board::extract_macro_chains(state, raw_comps);
      if(Stuck_board::is_stuck_board(state)) {
        this->stats.on_stuck_board_detected();
        int stuck_board_score= Stuck_board::solve_stuck_board_macro2(macro_chains);
        TT_out new_tt;
        new_tt.bound= Bound::EXACT;
        new_tt.value= static_cast<int16_t>(stuck_board_score);
        new_tt.depth= 127;
        new_tt.best_move= 255;
        tt.insert(sub_ctxs, new_tt);
        game_logic::print_board(state);
        std::cout << stuck_board_score << "\n";
        record_node(state, 127, stuck_board_score, static_cast<int>(Bound::EXACT));
        return stuck_board_score;
      }
      int original_move_count= game_logic::get_edge_num(moves);
      Stuck_board::stuck_board_prune(state, comp_type, moves);
      int pruned_move_count= game_logic::get_edge_num(moves);
      if(original_move_count > pruned_move_count) {
        this->stats.on_stuck_board_pruned(original_move_count - pruned_move_count);
      }
    }
    // 4. Filtering Moves
    if(game_logic::get_edge_num(moves) > 1) {
      Subboard_isomorphic::filter_moves(moves, sub_ctxs);
    }
    // 5. 開始展開子節點
    int best_value= -INF;
    int best_move_in_node= 255;
    int move_index= 0;
    auto evaluate_move= [&](int move) {
      move_index++;
      this->stats.on_move_evaluated(depth);
      Game_state next_state= state;
      int points_gained= game_logic::make_move(next_state, move);
      int val;
      if(points_gained > 0) {
        val= points_gained +
             negamax(next_state, depth - 1, alpha - points_gained, beta - points_gained);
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
    // 6. TT best move 排序
    if(tt_best_move != 255 && game_logic::test_bit(moves, tt_best_move)) {
      evaluate_move(tt_best_move);
      game_logic::clear_bit(moves, tt_best_move);
      if(alpha >= beta) {
        this->stats.on_ab_cutoff(move_index, current_empty_edges);
        goto Write_TT;
      }
    }
    if(alpha < beta) {
      order_move::Ordered_moves2 ordered= order_move::get_deg3012_moves(state, moves);
      auto process_moves= [&](edge_t current_moves) {
        if(!current_moves) return false;
        Fixed_vector<int, 64> spiral_moves=
            order_move::get_spiral_order(current_moves, true);
        for(int move: spiral_moves) {
          evaluate_move(move);
          if(alpha >= beta) {
            this->stats.on_ab_cutoff(move_index, current_empty_edges);
            return true;
          }
        }
        return false;
      };
      bool cutoff=
          process_moves(ordered.deg3_mask) || process_moves(ordered.deg1_inner_mask) ||
          process_moves(ordered.deg1_outer_mask) ||
          process_moves(ordered.deg0_inner_mask) ||
          process_moves(ordered.deg0_outer_mask) || process_moves(ordered.deg2_mask);
      (void)cutoff;
    }
Write_TT:
    TT_out new_tt;
    new_tt.value= static_cast<int16_t>(best_value);
    new_tt.depth= static_cast<int8_t>(depth);
    new_tt.best_move= static_cast<uint8_t>(best_move_in_node);
    int current_bound;
    if(best_value <= original_alpha) {
      new_tt.bound= Bound::UPPER;
      current_bound= static_cast<int>(Bound::UPPER);
    } else if(best_value >= beta) {
      new_tt.bound= Bound::LOWER;
      current_bound= static_cast<int>(Bound::LOWER);
    } else {
      new_tt.bound= Bound::EXACT;
      current_bound= static_cast<int>(Bound::EXACT);
    }
    tt.insert(sub_ctxs, new_tt);
    // 在返回前，將節點資料寫入局部緩衝區
    record_node(state, depth, best_value, current_bound);
    return best_value;
  }
  std::vector<int> extract_pv(Game_state state, int root_best_move, int depth_limit) {
    std::vector<int> pv;
    if(root_best_move == -1 || root_best_move == 255) { return pv; }
    int current_depth= depth_limit;
    int current_move= root_best_move;
    while(current_depth > 0 && !game_logic::is_terminal(state)) {
      pv.push_back(current_move);
      int pts= game_logic::make_move(state, current_move);
      if(pts == 0) { current_depth--; }
      if(current_depth <= 0 || game_logic::is_terminal(state)) break;
      // 1. 萃取子棋盤特徵
      Fixed_vector<edge_t, MAX_SUBBOARD> raw_comps= subboard::get_comps(state);
      Fixed_vector<Subboard_context, MAX_SUBBOARD> sub_ctxs;
      for(edge_t c: raw_comps) {
        edge_t clean= (~c) & game_logic::VALID_EDGES_MASK;
        if(!clean) continue;
        edge_t canon= subboard::get_canonical_component(clean);
        sub_ctxs.push_back({ c, clean, canon });
      }
      TT_out tt_res;
      // 2. 優先查表 (TT Probing)
      if(tt.lookup(sub_ctxs, tt_res, nullptr) && tt_res.best_move != 255) {
        current_move= tt_res.best_move;
        continue; // 成功查到，繼續往下追蹤
      }
      // 3. 【備用機制】：TT 未命中或遭覆寫，啟動帶有嚴格 Alpha-Beta 視窗的單層搜索
      edge_t moves= game_logic::get_legal_moves(state);
      if(!moves) break;
      int best_move= -1;
      int best_value= -INF;
      int alpha= -INF;
      int beta= INF;
      Fixed_vector<int, 64> spiral_moves= order_move::get_spiral_order(moves, true);
      for(int next_m: spiral_moves) {
        Game_state next_state= state;
        int p2= game_logic::make_move(next_state, next_m);
        int val;
        // 核心修正：正確傳遞並縮小 alpha/beta 視窗，拒絕開放視窗！
        if(p2 > 0) {
          val= p2 + negamax(next_state, current_depth - 1, alpha - p2, beta - p2);
        } else {
          val= p2 - negamax(next_state, current_depth - 1, -beta + p2, -alpha + p2);
        }
        if(val > best_value) {
          best_value= val;
          best_move= next_m;
        }
        // 動態推升 Alpha 以產生剪枝
        if(val > alpha) { alpha= val; }
        if(alpha >= beta) { break; } // 觸發剪枝，提早結束備用搜索
      }
      current_move= best_move;
      if(current_move == -1) break;
    }
    return pv;
  }
public:
  Negamax_TT_subboard_Stuckboard_par(
      int depth= 24, size_t tt_capacity= 1 << 24, int threads= 4)
      : max_depth(depth), tt(tt_capacity), num_threads(threads) {
    // 如果是深度監控模式，且要求多執行緒，強制降為 1 執行緒並報錯！
    if constexpr(std::is_same_v<Tracker, Monitor_stats>) {
      if(num_threads > 1) {
        std::cout << "[WARNING] Monitor_stats is NOT thread-safe!\n";
        std::cout << "          Forcing single-thread mode for accurate profiling.\n";
        num_threads= 1;
      }
    }
  }
  ~Negamax_TT_subboard_Stuckboard_par() { logger.stop(); }
  const Tracker& get_stats() const { return stats; }
  bool save_tt_to_disk(const std::string& filename) const {
    return tt.save_to_disk(filename);
  }
  bool load_tt_from_disk(const std::string& filename) {
    return tt.load_from_disk(filename);
  }
  void flush_local_buffer() {
    thread_local std::vector<Binary_record> local_buffer;
    if(!local_buffer.empty()) {
      logger.push_batch(local_buffer);
      // push_batch 內部會 move，如果沒 move 乾淨，保險起見清空一下
      local_buffer.clear();
    }
  }
  /*
   */
  ai_global::Search_result get_search_result(const Game_state& root_state,
      int depth_limit, bool find_all_scores= false, bool extract_path= true) {
    ai_global::Search_result result;
    result.best_move= -1;
    result.best_score= -INF;
    result.all_move_scores.assign(NUM_EDGES, -INF);
    edge_t moves= game_logic::get_legal_moves(root_state);
    int move_size= game_logic::get_edge_num(moves);
    this->stats.on_search_start(depth_limit, move_size);
    if(!moves) {
      this->stats.on_search_end();
      return result;
    }
    Fixed_vector<edge_t, MAX_SUBBOARD> raw_comps= subboard::get_comps(root_state);
    Fixed_vector<Subboard_context, MAX_SUBBOARD> sub_ctxs;
    for(edge_t c: raw_comps) {
      edge_t clean= (~c) & game_logic::VALID_EDGES_MASK;
      if(!clean) continue;
      edge_t canon= subboard::get_canonical_component(clean);
      sub_ctxs.push_back({ c, clean, canon });
    }
    if(move_size <= STUCK_BOARD_THRESHOLD) {
      this->stats.on_stuck_board_check();
      auto [comp_type, macro_chains]=
          Stuck_board::extract_macro_chains(root_state, raw_comps);
      int original_move_count= game_logic::get_edge_num(moves);
      Stuck_board::stuck_board_prune(root_state, comp_type, moves);
      int pruned_move_count= game_logic::get_edge_num(moves);
      if(original_move_count > pruned_move_count) {
        this->stats.on_stuck_board_pruned(original_move_count - pruned_move_count);
      }
    }
    edge_t original_moves= moves;
    if(game_logic::get_edge_num(moves) > 1) {
      Subboard_isomorphic::filter_moves(moves, sub_ctxs);
    }
    global_stop.store(false, std::memory_order_relaxed);
    std::vector<std::thread> helpers;
    for(int t= 1; t < num_threads; ++t) {
      helpers.emplace_back([this, root_state, depth_limit, t, moves]() {
        Fixed_vector<int, 64> move_list;
        edge_t temp_moves= moves;
        while(temp_moves) { move_list.push_back(game_logic::pop_lsb(temp_moves)); }
        // 賦予每個執行緒不同的亂數種子，確保他們探索不同的分支順序
        std::mt19937 rng(std::random_device{}() + t);
        // Lazy SMP 的核心：無窮迴圈（直到被主執行緒喊停）
        while(!global_stop.load(std::memory_order_relaxed)) {
          // 每次重新搜尋前都洗牌一次根節點的順序
          std::shuffle(move_list.begin(), move_list.end(), rng);
          int alpha= -INF;
          int beta= INF;
          for(int move: move_list) {
            if(global_stop.load(std::memory_order_relaxed)) break;
            Game_state next_state= root_state;
            int points_gained= game_logic::make_move(next_state, move);
            int val;
            // 【關鍵修正】：給小弟正常的 Alpha-Beta 視窗！
            if(points_gained > 0) {
              val= points_gained + negamax(next_state, depth_limit - 1,
                                       alpha - points_gained, beta - points_gained);
            } else {
              val= points_gained - negamax(next_state, depth_limit - 1,
                                       -beta + points_gained, -alpha + points_gained);
            }
            // 【關鍵修正】：小弟也必須更新 alpha，產生剪枝！
            if(val > alpha) { alpha= val; }
          }
        }
      });
    }
    int best_move= -1;
    int best_value= -INF;
    int alpha= -INF;
    int beta= INF;
    int move_index= 0;
    Fixed_vector<int, 64> spiral_root_moves= order_move::get_spiral_order(moves, true);
    for(int move: spiral_root_moves) {
      move_index++;
      Game_state next_state= root_state;
      int points_gained= game_logic::make_move(next_state, move);
      int val;
      int current_alpha= find_all_scores ? -INF : alpha;
      int current_beta= find_all_scores ? INF : beta;
      if(points_gained > 0) {
        val= points_gained + negamax(next_state, depth_limit - 1,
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
        this->stats.on_ab_cutoff(move_index, move_size);
        break;
      }
    }
    flush_local_buffer();
    global_stop.store(true, std::memory_order_relaxed);
    for(auto& th: helpers) {
      if(th.joinable()) th.join();
    }
    Subboard_isomorphic::restore(result, original_moves, sub_ctxs);
    this->stats.on_search_end();
    result.best_move= best_move;
    result.best_score= best_value;
    if(extract_path) { result.best_path= extract_pv(root_state, best_move, depth_limit); }
    return result;
  }
};
