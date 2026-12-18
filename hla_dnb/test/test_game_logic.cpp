#include "hla_dnb/core/position.hpp"
#include <doctest/doctest.h>
using namespace hla_dnb;
TEST_CASE("bitboard operations") {
  core::edge_t mask= 0;
  // 測試設定位元
  core::Position::set_bit(mask, 5);
  CHECK(core::Position::test_bit(mask, 5) == true);
  CHECK(core::Position::test_bit(mask, 4) == false);
  // 測試清除位元
  core::Position::clear_bit(mask, 5);
  CHECK(core::Position::test_bit(mask, 5) == false);
}
TEST_CASE("edge and move conversions") {
  // 測試橫向邊轉換
  int h_edge= core::Position::move_to_edge(0, 0, false);
  core::Move m1= core::Position::edge_to_move(h_edge);
  CHECK(m1.r == 0);
  CHECK(m1.c == 0);
  CHECK(m1.is_vertical == false);
  // 測試縱向邊轉換
  int v_edge= core::Position::move_to_edge(0, 0, true);
  core::Move m2= core::Position::edge_to_move(v_edge);
  CHECK(m2.r == 0);
  CHECK(m2.c == 0);
  CHECK(m2.is_vertical == true);
}
TEST_CASE("basic game logic: make_move") {
  core::Position st;
  // 初始狀態檢查
  CHECK(st.edges == 0);
  CHECK(st.current_player == 0); // 0 代表 P1
  CHECK(st.relative_score == 0);
  // 玩家 1 下第一步，不會得分
  int p1_pts= st.make_move(0);
  CHECK(p1_pts == 0);
  CHECK(st.current_player == 1); // 換手給 P2
  CHECK(core::Position::test_bit(st.edges, 0) == true);
  // 玩家 2 下第二步，不會得分
  int p2_pts= st.make_move(1);
  CHECK(p2_pts == 0);
  CHECK(st.current_player == 0); // 換手回 P1
}
TEST_CASE("terminal state check") {
  core::Position st;
  // 初始狀態不應為結束
  CHECK(st.is_terminal() == false);
  // 將所有合法邊填滿
  st.edges= core::VALID_EDGES_MASK;
  // 檢查是否判定為結束
  CHECK(st.is_terminal() == true);
}
TEST_CASE("edge counting") {
  core::edge_t edges= 0;
  // 初始狀態邊數為 0
  CHECK(core::Position::get_edge_num(edges) == 0);
  // 設定三個位元
  core::Position::set_bit(edges, 1);
  core::Position::set_bit(edges, 3);
  core::Position::set_bit(edges, 5);
  CHECK(core::Position::get_edge_num(edges) == 3);
}
