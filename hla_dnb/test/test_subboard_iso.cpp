//#include "../include/Game_state.hpp"
//#include "../include/subboard.hpp"
//#include <doctest/doctest.h>
//#ifdef TEST_VERBOSE
//#define DEBUG_PRINT_COMP(comp_mask, msg)                                         \
  //do {                                                                           \
    //std::cout << "=== " << msg << " ===\n";                                      \
    //Game_state st;                                                               \
    //st.edges = (comp_mask);                                                      \
    //game_logic::print_board(st);                                                 \
  //} while(0)
//#else
//#define DEBUG_PRINT_COMP(comp_mask, msg)
//#endif
//#if BOARD_W == 3 && BOARD_H == 3
//TEST_CASE("Subboard Isomorphic and Normalization tests") {
//SUBCASE("Offset without boundary edges (Free translation)") {
//// 1. 測試獨立的 1x1 浮動格子 (1,1)
//edge_t comp_box = game_logic::VALID_EDGES_MASK;
//game_logic::clear_bit(comp_box, game_logic::move_to_edge(1, 1, false)); // 上
//game_logic::clear_bit(comp_box, game_logic::move_to_edge(2, 1, false)); // 下
//game_logic::clear_bit(comp_box, game_logic::move_to_edge(1, 1, true));  // 左
//game_logic::clear_bit(comp_box, game_logic::move_to_edge(1, 2, true));  // 右
//DEBUG_PRINT_COMP(comp_box, "Original: 1x1 box at (1,1)");
//// 根據同構規則，(1,1) 已經是浮動格子的最左上角極限，正規化後不該移動
//edge_t norm_box = subboard::normalize_component(comp_box);
//DEBUG_PRINT_COMP(norm_box, "Normalized Box: Should NOT move");
//CHECK(norm_box == comp_box);
//// 2. 測試真正可以自由平移的單一橫向邊 H(2,1)
//edge_t comp_edge = game_logic::VALID_EDGES_MASK;
//game_logic::clear_bit(comp_edge, game_logic::move_to_edge(2, 1, false));
//DEBUG_PRINT_COMP(comp_edge, "Original: Horizontal edge at (2,1)");
//// 它不觸碰底部與右側，應該會往上 1 格 (delta_r=1)，往左 1 格 (delta_c=1)，變成 H(1,0)
//edge_t norm_edge = subboard::normalize_component(comp_edge);
//DEBUG_PRINT_COMP(norm_edge, "Normalized Edge: Should move to H(1,0)");
//CHECK(game_logic::test_bit(norm_edge, game_logic::move_to_edge(1, 0, false)) == false);
//}
//SUBCASE("Offset with boundary locking (Touch Right)") {
//// 測試單一垂直邊，貼齊右邊界 V(1,3)
//edge_t comp_edge = game_logic::VALID_EDGES_MASK;
//game_logic::clear_bit(comp_edge, game_logic::move_to_edge(1, 3, true));
//DEBUG_PRINT_COMP(comp_edge, "Original: Vertical edge at right boundary V(1,3)");
//// 因為貼齊右邊界 (c=3)，所以無法往左平移 (delta_c = 0)
//// 但上方有空間，可以往上平移 1 格 (delta_r = 1)，變成 V(0,3)
//edge_t norm_edge = subboard::normalize_component(comp_edge);
//DEBUG_PRINT_COMP(norm_edge, "Normalized: Move to V(0,3), left shift blocked");
//// 確認成功往上移動到 V(0,3)
//CHECK(game_logic::test_bit(norm_edge, game_logic::move_to_edge(0, 3, true)) == false);
//// 確認它沒有往左偏移到 V(0,2) 或是 V(1,2)
//CHECK(game_logic::test_bit(norm_edge, game_logic::move_to_edge(0, 2, true)) == true);
//CHECK(game_logic::test_bit(norm_edge, game_logic::move_to_edge(1, 2, true)) == true);
//}
//SUBCASE("Canonical component detection (老大檢測)") {
//// 構造形狀 A: 位於左上的 L 型 (由 3 條邊組成)
//edge_t comp_A = game_logic::VALID_EDGES_MASK;
//game_logic::clear_bit(comp_A, game_logic::move_to_edge(0, 0, false));
//game_logic::clear_bit(comp_A, game_logic::move_to_edge(0, 0, true));
//game_logic::clear_bit(comp_A, game_logic::move_to_edge(1, 0, true));
//// 構造形狀 B: 位於右下的反向 L 型 (形狀 A 的旋轉/平移變體)
//edge_t comp_B = game_logic::VALID_EDGES_MASK;
//game_logic::clear_bit(comp_B, game_logic::move_to_edge(3, 2, false));
//game_logic::clear_bit(comp_B, game_logic::move_to_edge(1, 3, true));
//game_logic::clear_bit(comp_B, game_logic::move_to_edge(2, 3, true));
//DEBUG_PRINT_COMP(comp_A, "Shape A (Top-Left L)");
//DEBUG_PRINT_COMP(comp_B, "Shape B (Bottom-Right L variant)");
//// 分別取得它們的老大 (Canonical form)
//edge_t canonical_A = subboard::get_canonical_component(comp_A);
//edge_t canonical_B = subboard::get_canonical_component(comp_B);
//DEBUG_PRINT_COMP(canonical_A, "Canonical Shape A");
//DEBUG_PRINT_COMP(canonical_B, "Canonical Shape B");
//// 驗證：無論原始形狀在何處或翻轉方向為何，最終取得的同構老大必須完全一致
//CHECK(canonical_A == canonical_B);
//}
//}
//#endif
