#pragma once
#include "hla_dnb/ai/ai_config.hpp" // 提供 INF
#include "hla_dnb/ai/ai_global.hpp" // 提供 Search_result
#include "hla_dnb/core/fixed_vector.hpp"
#include "hla_dnb/core/position.hpp"
#include <bit>
#include <cmath>
namespace hla_dnb::eval {
class Sd2_eval {
  //private:
public:
  enum class BOX_TYPE {
    STAR,
    HALF_CLOSED_CHAIN,
    CLOSED_CHAIN,
    SHORT_CHAIN,
    CHAIN,
    LOOP,
    OUT_OF_SCOPE
  };
  struct Topo_features {
    int N1;
    int N2;
    int Eout;
    int N;
    bool is_star;
    core::edge_t edges= 0;
    uint64_t box_mask= 0;
    uint64_t deg1_box_mask= 0;
  };
  struct Subboard {
    BOX_TYPE type;
    int N;
    core::edge_t edges= 0;
    uint64_t box_mask= 0;
    uint64_t deg1_box_mask= 0;
  };
  struct Sd2_prune_result {
    core::Position pruned_state;
    core::edge_t search_move_mask= 0;
    int pruned_points= 0;
    bool state_modified= false;
  };
  // ==============================================================================
  // Layer 1: 拓撲連通萃取 (Bitwise Flood-fill)
  // ==============================================================================
  static core::Fixed_vector<core::edge_t, core::MAX_SUBBOARD> get_components(
      const core::Position& state) {
    core::Fixed_vector<core::edge_t, core::MAX_SUBBOARD> comps;
    core::edge_t unvisited= state.get_legal_moves();
    while(unvisited) {
      int start_edge= core::Position::pop_lsb(unvisited);
      core::edge_t frontier= (static_cast<core::edge_t>(1) << start_edge);
      core::edge_t comp_edges= 0;
      while(frontier) {
        int curr= core::Position::pop_lsb(frontier);
        comp_edges|= (static_cast<core::edge_t>(1) << curr);
        unvisited&= ~(static_cast<core::edge_t>(1) << curr);
        auto [b1, b2]= core::Position::edge_to_box(curr);
        core::edge_t adjacent_empty= 0;
        if(b1 != -1) adjacent_empty|= ((~state.edges) & core::BOX_MASKS[b1]);
        if(b2 != -1) adjacent_empty|= ((~state.edges) & core::BOX_MASKS[b2]);
        frontier|= (adjacent_empty & unvisited);
      }
      comps.push_back(comp_edges);
    }
    return comps;
  }
  // ==============================================================================
  // Layer 2: 特徵映射層 (O(1) Popcount Extraction)
  // ==============================================================================
  static core::Fixed_vector<Topo_features, core::MAX_SUBBOARD> extract_features(
      const core::Position& state,
      const core::Fixed_vector<core::edge_t, core::MAX_SUBBOARD>& comps) {
    core::Fixed_vector<Topo_features, core::MAX_SUBBOARD> features_list;
    for(size_t i= 0; i < comps.size(); ++i) {
      core::edge_t comp_edges= comps[i];
      Topo_features feat= { 0, 0, 0, 0, false, comp_edges, 0, 0 };
      // 修正：補上 Position:: 命名空間
      feat.Eout= core::Position::popcount(comp_edges & core::BOUNDARY_EDGES_MASK);
      uint64_t box_mask= 0;
      core::edge_t temp_edges= comp_edges;
      while(temp_edges) {
        int e= core::Position::pop_lsb(temp_edges);
        auto [b1, b2]= core::Position::edge_to_box(e);
        if(b1 != -1) core::Position::set_bit(box_mask, b1);
        if(b2 != -1) core::Position::set_bit(box_mask, b2);
      }
      // 【終極修正】：總格子數 N 就是 box_mask 涵蓋的所有格子，絕不是只有 N1 + N2！
      feat.N= std::popcount(box_mask);
      uint64_t temp_boxes= box_mask;
      bool satisfies_star= true;
      uint64_t deg1_box_mask= 0;
      while(temp_boxes) {
        int b= core::Position::pop_lsb(temp_boxes);
        int empty_count= core::Position::popcount((~state.edges) & core::BOX_MASKS[b]);
        if(empty_count == 1) {
          feat.N1++;
          core::Position::set_bit(deg1_box_mask, b);
        } else if(empty_count == 2) {
          feat.N2++;
        }
      }
      core::edge_t check_edges= comp_edges;
      while(check_edges) {
        int e= core::Position::pop_lsb(check_edges);
        auto [b1, b2]= core::Position::edge_to_box(e);
        bool has_deg1_adj= (b1 != -1 && core::Position::test_bit(deg1_box_mask, b1)) ||
                           (b2 != -1 && core::Position::test_bit(deg1_box_mask, b2));
        if(!has_deg1_adj) {
          satisfies_star= false;
          break;
        }
      }
      feat.is_star= satisfies_star;
      feat.box_mask= box_mask;
      feat.deg1_box_mask= deg1_box_mask;
      features_list.push_back(feat);
    }
    return features_list;
  }
  // ==============================================================================
  // Layer 3: 決策分類層 (Topological Decision Tree)
  // ==============================================================================
  static core::Fixed_vector<Subboard, core::MAX_SUBBOARD> classify_components(
      const core::Fixed_vector<Topo_features, core::MAX_SUBBOARD>& features) {
    core::Fixed_vector<Subboard, core::MAX_SUBBOARD> subboards;
    for(size_t i= 0; i < features.size(); ++i) {
      const auto& f= features[i];
      if(f.is_star) {
        subboards.push_back(
            { BOX_TYPE::STAR, f.N, f.edges, f.box_mask, f.deg1_box_mask });
        continue;
      }
      //std::cout << "[DBG] " << f.N1 << " " << f.N2 << " " << f.N << "\n";
      if(f.N1 + f.N2 != f.N) {
        subboards.push_back(
            { BOX_TYPE::OUT_OF_SCOPE, f.N, f.edges, f.box_mask, f.deg1_box_mask });
        continue;
      }
      if(f.N1 == 0) {
        if(f.Eout == 0)
          subboards.push_back(
              { BOX_TYPE::LOOP, f.N, f.edges, f.box_mask, f.deg1_box_mask });
        else if(f.N >= 3)
          subboards.push_back(
              { BOX_TYPE::CHAIN, f.N, f.edges, f.box_mask, f.deg1_box_mask });
        else
          subboards.push_back(
              { BOX_TYPE::SHORT_CHAIN, f.N, f.edges, f.box_mask, f.deg1_box_mask });
      } else if(f.N1 == 1) {
        subboards.push_back(
            { BOX_TYPE::HALF_CLOSED_CHAIN, f.N, f.edges, f.box_mask, f.deg1_box_mask });
      } else {
        subboards.push_back(
            { BOX_TYPE::CLOSED_CHAIN, f.N, f.edges, f.box_mask, f.deg1_box_mask });
      }
    }
    return subboards;
  }
  // ==============================================================================
  // Layer 4 到 Layer 1: 終極疊代算子與分數收斂
  // ==============================================================================
  static int calculate_final_score(
      const core::Fixed_vector<Subboard, core::MAX_SUBBOARD>& subboards) {
    int star_size= 0, hc_count= 0, hc_size= 0, cc_count= 0, cc_size= 0;
    int k= 0, n= 0;
    // Layer 4 G 特徵統計
    int size_G= 0, chains_G= 0, chains3_G= 0;
    int loops_G= 0, loop4_G= 0, loop6_G= 0;
    for(size_t i= 0; i < subboards.size(); ++i) {
      const auto& sub= subboards[i];
      switch(sub.type) {
      case BOX_TYPE::STAR: star_size+= sub.N; break;
      case BOX_TYPE::HALF_CLOSED_CHAIN:
        hc_count++;
        hc_size+= sub.N;
        break;
      case BOX_TYPE::CLOSED_CHAIN:
        cc_count++;
        cc_size+= sub.N;
        break;
      case BOX_TYPE::SHORT_CHAIN:
        if(sub.N == 1)
          k++;
        else if(sub.N == 2)
          n++;
        break;
      case BOX_TYPE::CHAIN:
        size_G+= sub.N;
        chains_G++;
        if(sub.N == 3) chains3_G++;
        break;
      case BOX_TYPE::LOOP:
        size_G+= sub.N;
        loops_G++;
        if(sub.N == 4)
          loop4_G++;
        else if(sub.N == 6)
          loop6_G++;
        break;
      case BOX_TYPE::OUT_OF_SCOPE: return -ai::INF;
      }
    }
    // --- 定義核心函數 c(G) ---
    auto calc_cG= [](int sz, int ch, int lp, int ch3) {
      int tb= 4;
      if(sz == 0)
        tb= 0;
      else if(ch == 0 && lp >= 1)
        tb= 8;
      else if(lp >= 1 && ch3 >= 1 && ch == ch3)
        tb= 6;
      else
        tb= 4;
      return sz - 4 * ch - 8 * lp + tb;
    };
    int v= 0;
    int theta= chains3_G;
    int c_G= calc_cG(size_G, chains_G, loops_G, chains3_G);
    // 嚴格判定 G == 4l + 3 + 3
    bool is_4l_3_3=
        (size_G == 10 && loops_G == 1 && loop4_G == 1 && chains_G == 2 && chains3_G == 2);
    if(c_G >= 2) {
      v= c_G; // 規則 (1)
    } else if(c_G == 0 && loop4_G > 0 && !is_4l_3_3) {
      v= 0; // 規則 (2)
    } else if(theta == 0 || (theta == 1 && (size_G % 4 == 3))) {
      // 規則 (3)
      bool include_3chains= ((chains_G - chains3_G) == 0);
      // 計算 G0 特徵
      int size_G0= 0, chains_G0= 0, loops_G0= 0, chains3_G0= 0;
      for(size_t i= 0; i < subboards.size(); ++i) {
        const auto& sub= subboards[i];
        if(sub.type == BOX_TYPE::LOOP && sub.N >= 8) {
          size_G0+= sub.N;
          loops_G0++;
        } else if(sub.type == BOX_TYPE::CHAIN && sub.N >= 4) {
          size_G0+= sub.N;
          chains_G0++;
        } else if(include_3chains && sub.type == BOX_TYPE::CHAIN && sub.N == 3) {
          size_G0+= sub.N;
          chains_G0++;
          chains3_G0++;
        }
      }
      int x_0= calc_cG(size_G0, chains_G0, loops_G0, chains3_G0);
      int s= loop6_G;
      int theta_prime= include_3chains ? 0 : chains3_G;
      int f= loop4_G;
      v= x_0;
      for(int i= 0; i < s; ++i) v= std::abs(v - 4) + 2;
      for(int i= 0; i < theta_prime; ++i) v= v - 1;
      for(int i= 0; i < f; ++i) v= std::abs(v - 4);
    } else {
      v= (size_G % 2 != 0) ? 1 : 2; // 規則 (4)
    }
    // Layer 3: Short Chains
    bool k_odd= (k % 2 != 0);
    bool n_odd= (n % 2 != 0);
    if(k_odd && n_odd)
      v= v - 1;
    else if(k_odd && !n_odd)
      v= 1 - v;
    else if(!k_odd && n_odd)
      v= 2 - v;
    // Layer 2: Half-closed and Closed Chains
    int S_L2= hc_size + cc_size;
    if(hc_count == 0 && cc_count > 0) {
      v= (v <= 4) ? (v - S_L2) : (8 - v - S_L2);
    } else if(hc_count > 0) {
      v= (v <= 2) ? (v - S_L2) : (4 - v - S_L2);
    }
    // Layer 1: Stars
    return v - star_size;
  }
public:
  static void print_components(
      const core::Fixed_vector<Subboard, core::MAX_SUBBOARD>& subboards) {
    auto type_to_str= [](BOX_TYPE t) {
      switch(t) {
      case BOX_TYPE::STAR: return "STAR";
      case BOX_TYPE::HALF_CLOSED_CHAIN: return "HALF_CLOSED_CHAIN (hc)";
      case BOX_TYPE::CLOSED_CHAIN: return "CLOSED_CHAIN (cc)";
      case BOX_TYPE::SHORT_CHAIN: return "SHORT_CHAIN";
      case BOX_TYPE::CHAIN: return "CHAIN";
      case BOX_TYPE::LOOP: return "LOOP";
      default: return "OUT_OF_SCOPE";
      }
    };
    std::cout << "\n[SD2 Debug] Classified Subboards (" << subboards.size()
              << " total):\n";
    for(size_t i= 0; i < subboards.size(); ++i) {
      std::cout << "  -> Comp " << i << " | Type: " << type_to_str(subboards[i].type)
                << ", Box Count (N): " << subboards[i].N << "\n";
    }
    std::cout << "----------------------------------------\n";
  }
  // ==============================================================================
  // 對外開放接口 (Public API)
  // ==============================================================================
  static core::Fixed_vector<Subboard, core::MAX_SUBBOARD> get_subboards(
      const core::Position& state) {
    auto comps= get_components(state);
    auto features= extract_features(state, comps);
    return classify_components(features);
  }
  static int evaluate_score(const core::Position& state) {
    //state.print_board();
    auto subboards= get_subboards(state);
    //print_components(subboards);
    return calculate_final_score(subboards);
  }
  static Sd2_prune_result sd2_prune(const core::Position& state,
      const core::Fixed_vector<Subboard, core::MAX_SUBBOARD>& subboards) {
    Sd2_prune_result res;
    res.pruned_state= state;
    res.pruned_points= 0;
    res.state_modified= false;

    auto eat_subboard= [&](const Subboard& sub) {
      res.pruned_state.edges|= sub.edges;
      res.pruned_points+= sub.N;
      if(res.pruned_state.current_player == 0)
        res.pruned_state.relative_score+= static_cast<core::relative_score_t>(sub.N);
      else
        res.pruned_state.relative_score-= static_cast<core::relative_score_t>(sub.N);
      res.state_modified= true;
    };

    // Step 1: 吃掉所有 STAR，同時收集控制鏈索引與 OUT_OF_SCOPE 空邊
    core::Fixed_vector<size_t, core::MAX_SUBBOARD> hc_indices;
    core::Fixed_vector<size_t, core::MAX_SUBBOARD> cc_indices;
    core::edge_t oos_edges= 0;
    for(size_t i= 0; i < subboards.size(); ++i) {
      if(subboards[i].type == BOX_TYPE::STAR) {
        eat_subboard(subboards[i]);
      } else if(subboards[i].type == BOX_TYPE::HALF_CLOSED_CHAIN) {
        hc_indices.push_back(i);
      } else if(subboards[i].type == BOX_TYPE::CLOSED_CHAIN) {
        cc_indices.push_back(i);
      } else if(subboards[i].type == BOX_TYPE::OUT_OF_SCOPE) {
        oos_edges|= subboards[i].edges;
      }
    }

    // Step 2: 合併多個控制鏈（hc + cc > 1 時優先吃掉 CLOSED_CHAIN 至剩 1 個）
    size_t cc_eaten= 0;
    size_t hc_eaten= 0;
    size_t total_ctrl= hc_indices.size() + cc_indices.size();
    while(total_ctrl > 1) {
      if(cc_eaten < cc_indices.size()) {
        eat_subboard(subboards[cc_indices[cc_eaten++]]);
      } else {
        eat_subboard(subboards[hc_indices[hc_eaten++]]);
      }
      --total_ctrl;
    }

    // Step 3 & Step 4 (A == 1): 縮減單個剩餘控制鏈並回傳對應掩碼（含所有 OUT_OF_SCOPE 空邊）
    if(total_ctrl == 1) {
      if(hc_eaten < hc_indices.size()) {
        const Subboard& ctrl= subboards[hc_indices[hc_eaten]];
        uint64_t deg1_mask= ctrl.deg1_box_mask;
        int curr_box= core::Position::pop_lsb(deg1_mask);
        core::edge_t rem_edges= ctrl.edges;
        int to_eat= ctrl.N - 2;
        for(int step= 0; step < to_eat; ++step) {
          core::edge_t box_empty= (~res.pruned_state.edges) & core::BOX_MASKS[curr_box];
          int e= core::Position::pop_lsb(box_empty);
          int pts= res.pruned_state.make_move(e);
          res.pruned_points+= pts;
          res.state_modified= true;
          core::Position::clear_bit(rem_edges, e);
          auto [b1, b2]= core::Position::edge_to_box(e);
          curr_box= (b1 == curr_box) ? b2 : b1;
        }
        res.search_move_mask= rem_edges | oos_edges;
        return res;
      } else {
        const Subboard& ctrl= subboards[cc_indices[cc_eaten]];
        uint64_t deg1_mask= ctrl.deg1_box_mask;
        int curr_box= core::Position::pop_lsb(deg1_mask);
        int other_end_box= core::Position::pop_lsb(deg1_mask);
        int to_eat= ctrl.N - 4;
        for(int step= 0; step < to_eat; ++step) {
          core::edge_t box_empty= (~res.pruned_state.edges) & core::BOX_MASKS[curr_box];
          int e= core::Position::pop_lsb(box_empty);
          int pts= res.pruned_state.make_move(e);
          res.pruned_points+= pts;
          res.state_modified= true;
          auto [b1, b2]= core::Position::edge_to_box(e);
          curr_box= (b1 == curr_box) ? b2 : b1;
        }
        core::edge_t end1_empty= (~res.pruned_state.edges) & core::BOX_MASKS[curr_box];
        int e_end1= core::Position::pop_lsb(end1_empty);
        core::edge_t end2_empty=
            (~res.pruned_state.edges) & core::BOX_MASKS[other_end_box];
        int e_end2= core::Position::pop_lsb(end2_empty);
        int chosen_deg1_box= (e_end1 < e_end2) ? curr_box : other_end_box;
        int chosen_end_edge= (e_end1 < e_end2) ? e_end1 : e_end2;
        auto [cb1, cb2]= core::Position::edge_to_box(chosen_end_edge);
        int chosen_deg2_box= (cb1 == chosen_deg1_box) ? cb2 : cb1;
        res.search_move_mask=
            ((~res.pruned_state.edges) & core::BOX_MASKS[chosen_deg2_box]) | oos_edges;
        return res;
      }
    }

    // Step 4 (A == 0): 僅剩 SHORT_CHAIN / CHAIN / LOOP / OUT_OF_SCOPE
    core::edge_t sc1_all_edges= 0;
    core::edge_t sc2_shared_edges= 0;
    for(size_t i= 0; i < subboards.size(); ++i) {
      const auto& sub= subboards[i];
      if(sub.type == BOX_TYPE::SHORT_CHAIN) {
        if(sub.N == 1) {
          sc1_all_edges|= sub.edges;
        } else if(sub.N == 2) {
          uint64_t bm= sub.box_mask;
          int b1= core::Position::pop_lsb(bm);
          int b2= core::Position::pop_lsb(bm);
          sc2_shared_edges|= (sub.edges & core::BOX_MASKS[b1] & core::BOX_MASKS[b2]);
        }
      }
    }
    core::edge_t mask= oos_edges;
    if(sc1_all_edges != 0) {
      int min_e= core::Position::pop_lsb(sc1_all_edges);
      core::Position::set_bit(mask, min_e);
      // 純 SD2 盤面（無 OUT_OF_SCOPE）下開 1sc 必為最佳（Theorem 4.1）；
      // 但若存在 OUT_OF_SCOPE，V(CHAIN/LOOP + OOS) 可能 > 0，開啟 CHAIN/LOOP 可能嚴格優於開 1sc 與 OOS，
      // 故仍須保留各不同長度 CHAIN / LOOP 的代表空邊。
      if(oos_edges == 0) {
        res.search_move_mask= mask;
        return res;
      }
    } else if(sc2_shared_edges != 0) {
      int min_e= core::Position::pop_lsb(sc2_shared_edges);
      core::Position::set_bit(mask, min_e);
      if(oos_edges == 0) {
        res.search_move_mask= mask;
        return res;
      }
    }
    // 當 OUT_OF_SCOPE 存在（或 A == 0 && B == 0）時，
    // 同長度 CHAIN（或同長度 LOOP）之所有空邊等價，每種長度各保留 1 條最小索引空邊。
    uint64_t processed_chain_n= 0;
    uint64_t processed_loop_n= 0;
    for(size_t i= 0; i < subboards.size(); ++i) {
      const auto& sub= subboards[i];
      if(sub.type == BOX_TYPE::CHAIN) {
        if(core::Position::test_bit(processed_chain_n, sub.N)) continue;
        core::Position::set_bit(processed_chain_n, sub.N);
        core::edge_t same_n_edges= sub.edges;
        for(size_t j= i + 1; j < subboards.size(); ++j) {
          if(subboards[j].type == BOX_TYPE::CHAIN && subboards[j].N == sub.N) {
            same_n_edges|= subboards[j].edges;
          }
        }
        int min_e= core::Position::pop_lsb(same_n_edges);
        core::Position::set_bit(mask, min_e);
      } else if(sub.type == BOX_TYPE::LOOP) {
        if(core::Position::test_bit(processed_loop_n, sub.N)) continue;
        core::Position::set_bit(processed_loop_n, sub.N);
        core::edge_t same_n_edges= sub.edges;
        for(size_t j= i + 1; j < subboards.size(); ++j) {
          if(subboards[j].type == BOX_TYPE::LOOP && subboards[j].N == sub.N) {
            same_n_edges|= subboards[j].edges;
          }
        }
        int min_e= core::Position::pop_lsb(same_n_edges);
        core::Position::set_bit(mask, min_e);
      }
    }
    if(mask != 0) {
      res.search_move_mask= mask;
      return res;
    }

    res.search_move_mask= res.pruned_state.get_legal_moves();
    return res;
  }
  static Sd2_prune_result sd2_prune(const core::Position& state) {
    auto subboards= get_subboards(state);
    return sd2_prune(state, subboards);
  }
  static ai::Search_result get_search_result(const core::Position& state) {
    ai::Search_result result;
    result.best_move= -1;
    result.best_score= ai::INF; // 此演算法邏輯為尋找 min_score
    result.all_move_scores.assign(core::NUM_EDGES, -ai::INF);
    core::edge_t unvisited= state.get_legal_moves();
    int min_score= ai::INF;
    while(unvisited) {
      int e= core::Position::pop_lsb(unvisited);
      core::Position next_st= state;
      // make_move 現在回傳得分
      int captured_boxes= next_st.make_move(e);
      int v_next= evaluate_score(next_st);
      int current_move_score= (captured_boxes > 0) ? (v_next) : (-v_next);
      result.all_move_scores[e]= current_move_score;
      if(current_move_score < min_score) {
        min_score= current_move_score;
        result.best_move= e;
      }
    }
    result.best_score= min_score;
    return result;
  }
};
} // namespace hla_dnb::eval
