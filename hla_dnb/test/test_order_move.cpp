#include "hla_dnb/core/position.hpp"
#include "hla_dnb/eval/order_move.hpp"
#include <algorithm>
#include <doctest/doctest.h>
#include <vector>
using namespace hla_dnb;
#if HLA_DNB_BOARD_W == 5 && HLA_DNB_BOARD_H == 5
TEST_CASE("Move Ordering and Spiral generation (5x5)") {
  SUBCASE("Boundary and Inner Edges Mask Calculation") {
    // 5x5 盤面總共有 60 條邊。
    // 上下各 5 條橫邊，左右各 5 條縱邊 => 共 20 條邊界邊。
    int boundary_count= core::Position::get_edge_num(core::BOUNDARY_EDGES_MASK);
    int inner_count=
        core::Position::get_edge_num(eval::INNER_EDGES_MASK & core::VALID_EDGES_MASK);
    CHECK_MESSAGE(
        boundary_count == 20, "5x5 board should have exactly 20 boundary edges");
    CHECK_MESSAGE(inner_count == 40, "5x5 board should have exactly 40 inner edges");
    // 確保交集為空
    CHECK((core::BOUNDARY_EDGES_MASK & eval::INNER_EDGES_MASK) == 0);
  }
  SUBCASE("Spiral Ordering (Inside-Out) correctly sorts edges by center distance") {
    // 取出所有 60 條合法邊來做螺旋排序
    core::edge_t all_moves= core::VALID_EDGES_MASK;
    auto spiral_moves= eval::get_spiral_order(all_moves, true);
    CHECK(spiral_moves.size() == 60);
    // 抽樣特定邊，驗證相對排序位置
    int center_h= core::Position::move_to_edge(2, 2, false); // 靠近中心的橫邊 H(2,2)
    int center_v= core::Position::move_to_edge(2, 2, true); // 靠近中心的縱邊 V(2,2)
    int corner_h= core::Position::move_to_edge(0, 0, false); // 左上角邊界橫邊 H(0,0)
    int corner_v= core::Position::move_to_edge(4, 5, true); // 右下角邊界縱邊 V(4,5)
    // 取得該邊在序列中的 Index
    auto get_pos= [&](int edge) {
      auto it= std::find(spiral_moves.begin(), spiral_moves.end(), edge);
      return std::distance(spiral_moves.begin(), it);
    };
    int pos_center_h= get_pos(center_h);
    int pos_center_v= get_pos(center_v);
    int pos_corner_h= get_pos(corner_h);
    int pos_corner_v= get_pos(corner_v);
    // 驗證：中心邊必須比角落邊界邊更早被彈出 (Index 較小)
    CHECK_MESSAGE(pos_center_h < pos_corner_h,
        "Center horizontal edge should be prioritized over corner edge");
    CHECK_MESSAGE(pos_center_v < pos_corner_v,
        "Center vertical edge should be prioritized over corner edge");
    // 具體驗證：中心邊應該在非常前面 (前 10 個)，角落邊應該在很後面
    CHECK(pos_center_h < 12);
    CHECK(pos_corner_h > 45);
  }
  SUBCASE("Degree Masking correctly categorizes inner and outer safe moves") {
    core::Position st;
    // 構造一個測試情境：
    // Box 0 (左上角)：畫上 3 條邊，讓它成為 Deg 3 (聽牌) 狀態
    core::Position::set_bit(st.edges, core::Position::move_to_edge(0, 0, false)); // 上
    core::Position::set_bit(st.edges, core::Position::move_to_edge(0, 0, true));  // 左
    core::Position::set_bit(st.edges, core::Position::move_to_edge(1, 0, false)); // 下
    // 缺口的邊是右側 V(0,1)，這條邊應該被分到 deg3_mask
    core::edge_t legal_moves= st.get_legal_moves();
    eval::Ordered_moves2 ordered= eval::get_deg3012_moves(st, legal_moves);
    // 1. 驗證得分步 (Deg 3)
    int scoring_move= core::Position::move_to_edge(0, 1, true);
    CHECK_MESSAGE(core::Position::test_bit(ordered.deg3_mask, scoring_move) == true,
        "Missing edge in Box 0 should be in deg3_mask");
    // 確保它沒有被重複分到其他 Mask
    CHECK(core::Position::test_bit(ordered.deg2_mask, scoring_move) == false);
    CHECK(core::Position::test_bit(ordered.deg1_inner_mask, scoring_move) == false);
    // 2. 驗證 Inner vs Outer 邊界分類
    int outer_move= core::Position::move_to_edge(5, 4, false);
    int inner_move= core::Position::move_to_edge(2, 2, false); // 盤面正中央的橫邊 (內部)
    // 因為周圍都沒畫線，這兩條邊所在的 Box 都是 Deg 0
    // 所以它們應該分別落入 deg0_outer 和 deg0_inner
    CHECK_MESSAGE(core::Position::test_bit(ordered.deg0_outer_mask, outer_move) == true,
        "Boundary edge should be in deg0_outer_mask");
    CHECK_MESSAGE(core::Position::test_bit(ordered.deg0_inner_mask, inner_move) == true,
        "Center edge should be in deg0_inner_mask");
    // 互相排斥驗證
    CHECK(core::Position::test_bit(ordered.deg0_inner_mask, outer_move) == false);
    CHECK(core::Position::test_bit(ordered.deg0_outer_mask, inner_move) == false);
  }
}
#endif
