#include "hla_dnb/ai/iterative_deepening.hpp"
#include "hla_dnb/ai/negamax_tt.hpp"
#include "hla_dnb/ai/negamax_tt_sd2.hpp"
#include "hla_dnb/core/position.hpp"
#include "hla_dnb/eval/sd2_eval.hpp"
#include "hla_dnb/tt/tt_isomorphic.hpp"
#include "ludii_protocol.hpp"
#include <chrono>
#include <doctest/doctest.h>
#include <memory>
#include <random>

using namespace hla_dnb;

#if HLA_DNB_BOARD_W == 5 && HLA_DNB_BOARD_H == 5
TEST_CASE("5x5 bitboard, geometry, and Ludii protocol bijection") {
  CHECK(core::NUM_BOXES == 25);
  CHECK(core::NUM_H_EDGES == 30);
  CHECK(core::NUM_V_EDGES == 30);
  CHECK(core::NUM_EDGES == 60);
  CHECK(sizeof(core::edge_t) == 8);
  CHECK(core::MAX_SUBBOARD == 20);
  CHECK(core::Position::popcount(core::VALID_EDGES_MASK) == 60);

  for(int i= 0; i < core::NUM_EDGES; ++i) {
    int local= ludii::Ludii_protocol::ludii_to_local_edge(i);
    CHECK(local >= 0);
    CHECK(local < core::NUM_EDGES);
    CHECK(ludii::Ludii_protocol::local_edge_to_ludii(local) == i);
  }
  CHECK(ludii::Ludii_protocol::ludii_to_local_edge(-1) == -1);
  CHECK(ludii::Ludii_protocol::ludii_to_local_edge(60) == -1);

  int h= 0, w= 0;
  CHECK(ludii::Ludii_protocol::infer_square_board_from_edges(60, h, w));
  CHECK(h == 5);
  CHECK(w == 5);

  CHECK(ludii::Ludii_protocol::is_empty_legal_response("legal\n") == true);
  CHECK(ludii::Ludii_protocol::is_empty_legal_response("legal\r\n") == true);
  CHECK(ludii::Ludii_protocol::is_empty_legal_response("legal") == true);
  CHECK(ludii::Ludii_protocol::is_empty_legal_response("") == false);
  CHECK(ludii::Ludii_protocol::is_empty_legal_response(
            "legal\n0 - [[Add:type=Edge,to=0,what=1,decision=true]]\n") == false);
}

TEST_CASE("5x5 TT_isomorphic symmetry maps and inverses") {
  for(int i= 0; i < core::NUM_EDGES; ++i) {
    CHECK(tt::Symmetry_core::hor_map[tt::Symmetry_core::hor_map[i]] == i);
    CHECK(tt::Symmetry_core::ver_map[tt::Symmetry_core::ver_map[i]] == i);
    CHECK(tt::Symmetry_core::rot180_map[tt::Symmetry_core::rot180_map[i]] == i);
    CHECK(tt::Symmetry_core::diag_map[tt::Symmetry_core::diag_map[i]] == i);
    CHECK(tt::Symmetry_core::antidiag_map[tt::Symmetry_core::antidiag_map[i]] == i);
    CHECK(tt::Symmetry_core::rot270_map[tt::Symmetry_core::rot90_map[i]] == i);
    CHECK(tt::Symmetry_core::rot90_map[tt::Symmetry_core::rot270_map[i]] == i);
  }

  std::mt19937_64 rng(55555);
  for(int t= 0; t < 200; ++t) {
    core::Position st;
    st.edges= rng() & core::VALID_EDGES_MASK;
    auto info= tt::TT_isomorphic::get_canonical_info(st);
    CHECK((info.canonical_state.edges & ~core::VALID_EDGES_MASK) == 0);
    if(info.forward_map) {
      REQUIRE(info.inverse_map != nullptr);
      auto mapped= tt::Symmetry_core::apply_map(st.edges, info.forward_map);
      CHECK(mapped == info.canonical_state.edges);
      CHECK(tt::Symmetry_core::apply_map(mapped, info.inverse_map) == st.edges);
    }
  }
}

TEST_CASE("5x5 Sd2_eval max component boundary and exact endgame parity") {
  core::Position max_comp_pos;
  max_comp_pos.edges= core::VALID_EDGES_MASK;
  for(int c= 0; c < 5; ++c) {
    core::Position::clear_bit(max_comp_pos.edges, core::Position::hor_idx(0, c));
    core::Position::clear_bit(max_comp_pos.edges, core::Position::hor_idx(5, c));
  }
  for(int r= 1; r <= 3; ++r) {
    core::Position::clear_bit(max_comp_pos.edges, core::Position::ver_idx(r, 0));
    core::Position::clear_bit(max_comp_pos.edges, core::Position::ver_idx(r, 5));
  }
  core::Position::clear_bit(max_comp_pos.edges, core::Position::ver_idx(1, 2));
  core::Position::clear_bit(max_comp_pos.edges, core::Position::ver_idx(2, 2));
  core::Position::clear_bit(max_comp_pos.edges, core::Position::ver_idx(3, 2));
  core::Position::clear_bit(max_comp_pos.edges, core::Position::hor_idx(2, 3));

  auto comps= eval::Sd2_eval::get_components(max_comp_pos);
  CHECK(comps.size() == core::MAX_SUBBOARD);
  CHECK(eval::Sd2_eval::evaluate_score(max_comp_pos) == -24);

  auto ai_sd2= std::make_unique<ai::Negamax_tt_sd2<(1 << 18)>>();
  auto ai_plain= std::make_unique<ai::Negamax_tt<(1 << 18)>>();
  std::mt19937_64 rng(20260505);
  for(int trial= 0; trial < 20; ++trial) {
    core::Position st;
    st.edges= core::VALID_EDGES_MASK;
    int target_empty= 5 + (trial % 4);
    for(int k= 0; k < target_empty; ++k) {
      core::Position::clear_bit(st.edges, static_cast<int>(rng() % core::NUM_EDGES));
    }
    int empty_cnt= core::Position::get_empty_edge_num(st.edges);
    if(empty_cnt == 0) continue;
    auto r_sd2= ai_sd2->get_search_result(st, empty_cnt, false, false);
    auto r_plain= ai_plain->get_search_result(st, empty_cnt, false, false);
    CHECK(r_sd2.best_score == r_plain.best_score);
    CHECK(r_sd2.best_move >= 0);
    CHECK(r_sd2.best_move < core::NUM_EDGES);
    CHECK(!core::Position::test_bit(st.edges, r_sd2.best_move));
  }
}

TEST_CASE("5x5 Negamax_tt_sd2 full game with TT=2^24 and 5ms time_limit") {
  auto engine= std::make_unique<ai::Negamax_tt_sd2<(1 << 24)>>();
  core::Position pos;
  int move_count= 0;
  while(!pos.is_terminal()) {
    int depth= core::Position::get_empty_edge_num(pos.edges);
    int completed= 0;
    auto res= ai::search_with_time_limit(*engine, pos, depth, 5, false, false, &completed);
    REQUIRE(res.best_move >= 0);
    REQUIRE(res.best_move < core::NUM_EDGES);
    REQUIRE(!core::Position::test_bit(pos.edges, res.best_move));
    pos.make_move(res.best_move);
    move_count++;
  }
  CHECK(move_count == 60);
}
#endif
