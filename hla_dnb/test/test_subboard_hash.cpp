//#include "../include/Fixed_vector.hpp" // 引入 Fixed_vector
//#include "../include/Game_state.hpp"
//#include "../include/TT_global.hpp"
//#include "../include/subboard.hpp"
//#include <doctest/doctest.h>
//#include <iostream>
//#include <vector>
//// 控制是否要印出詳細的解剖報告
//#ifndef TEST_VERBOSE
//#define TEST_VERBOSE true
//#endif
//// 輔助函數：手動將 ASCII 盤面設定轉化為 edge_t
//edge_t create_board_from_edges(const std::vector<std::pair<int, int>>& h_edges,
    //const std::vector<std::pair<int, int>>& v_edges) {
  //edge_t edges= 0;
  //for(auto [r, c]: h_edges) {
    //game_logic::set_bit(edges, game_logic::move_to_edge(r, c, false));
  //}
  //for(auto [r, c]: v_edges) {
    //game_logic::set_bit(edges, game_logic::move_to_edge(r, c, true));
  //}
  //return edges;
//}
//// 輔助函數：印出子棋局
//void print_edge_as_board(edge_t edges, const std::string& label) {
//#if TEST_VERBOSE
  //std::cout << "--- " << label << " ---\n";
  //Game_state temp;
  //// 在淨化後的遮罩中，1 代表我們要關注的形狀（原本的空邊）
  //temp.edges= edges;
  //game_logic::print_board(temp);
  //std::cout << "\n";
//#endif
//}
//#if BOARD_W == 4 && BOARD_H == 3
//TEST_CASE("Subboard Canonicalization and Hash Collision Test (3x4)") {
  //// 構造盤面 A (ID 11)
  //// 橫邊 H: (1,0), (1,1), (1,2), (1,3), (2,0), (2,3)
  //// 縱邊 V: (0,2), (1,2), (2,1), (2,2), (2,3)
  //std::vector<std::pair<int, int>> hA= { { 1, 0 }, { 1, 1 }, { 1, 2 }, { 1, 3 }, { 2, 0 },
    //{ 2, 3 } };
  //std::vector<std::pair<int, int>> vA= { { 0, 2 }, { 1, 2 }, { 2, 1 }, { 2, 2 },
    //{ 2, 3 } };
  //edge_t board_A_edges= create_board_from_edges(hA, vA);
  //// 構造盤面 B (ID 13)
  //// 橫邊 H: (0,0), (0,3), (1,0), (1,1), (1,2), (1,3), (2,0), (2,3)
  //// 縱邊 V: (0,2), (1,2), (2,1), (2,2), (2,3)
  //std::vector<std::pair<int, int>> hB= { { 0, 0 }, { 0, 3 }, { 1, 0 }, { 1, 1 }, { 1, 2 },
    //{ 1, 3 }, { 2, 0 }, { 2, 3 } };
  //std::vector<std::pair<int, int>> vB= { { 0, 2 }, { 1, 2 }, { 2, 1 }, { 2, 2 },
    //{ 2, 3 } };
  //edge_t board_B_edges= create_board_from_edges(hB, vB);
  //Game_state state_A, state_B;
  //state_A.edges= board_A_edges;
  //state_B.edges= board_B_edges;
//#if TEST_VERBOSE
  //std::cout << "\n============================================\n";
  //std::cout << "        BOARD A (Formerly ID 11)            \n";
  //std::cout << "============================================\n";
  //game_logic::print_board(state_A);
//#endif
  //// 1. 萃取 Board A 的子棋局並轉換為 Subboard_context
  //// 【修正】改用 auto 承接 Fixed_vector
  //auto raw_comps_A= subboard::get_comps(state_A);
  //CHECK(raw_comps_A.size() == 6); // 確認確實是 6 個組件
  //// 【修正】改用 Fixed_vector 陣列
  //Fixed_vector<Subboard_context, MAX_SUBBOARD> ctxs_A;
  //for(size_t i= 0; i < raw_comps_A.size(); ++i) {
    //edge_t c= raw_comps_A[i];
    //edge_t clean= (~c) & game_logic::VALID_EDGES_MASK;
    //if(!clean) continue;
    //edge_t canon= subboard::get_canonical_component(clean);
    //ctxs_A.push_back({ c, clean, canon });
    //print_edge_as_board(clean, "Board A - Clean Subboard " + std::to_string(i + 1));
    //print_edge_as_board(canon, "Board A - Canonical Subboard " + std::to_string(i + 1));
  //}
  //uint64_t hash_A= bit_hash::get_subboard_hash(ctxs_A);
//#if TEST_VERBOSE
  //std::cout << "\n============================================\n";
  //std::cout << "        BOARD B (Formerly ID 13)            \n";
  //std::cout << "============================================\n";
  //game_logic::print_board(state_B);
//#endif
  //// 2. 萃取 Board B 的子棋局並轉換為 Subboard_context
  //// 【修正】改用 auto 承接 Fixed_vector
  //auto raw_comps_B= subboard::get_comps(state_B);
  //CHECK(raw_comps_B.size() == 6); // 確認確實是 6 個組件
  //// 【修正】改用 Fixed_vector 陣列
  //Fixed_vector<Subboard_context, MAX_SUBBOARD> ctxs_B;
  //for(size_t i= 0; i < raw_comps_B.size(); ++i) {
    //edge_t c= raw_comps_B[i];
    //edge_t clean= (~c) & game_logic::VALID_EDGES_MASK;
    //if(!clean) continue;
    //edge_t canon= subboard::get_canonical_component(clean);
    //ctxs_B.push_back({ c, clean, canon });
    //print_edge_as_board(clean, "Board B - Clean Subboard " + std::to_string(i + 1));
    //print_edge_as_board(canon, "Board B - Canonical Subboard " + std::to_string(i + 1));
  //}
  //uint64_t hash_B= bit_hash::get_subboard_hash(ctxs_B);
//#if TEST_VERBOSE
  //std::cout << "\n============================================\n";
  //std::cout << "               HASH REPORT                  \n";
  //std::cout << "============================================\n";
  //std::cout << "Board A Hash: 0x" << std::hex << std::uppercase << hash_A << std::dec
            //<< "\n";
  //std::cout << "Board B Hash: 0x" << std::hex << std::uppercase << hash_B << std::dec
            //<< "\n";
  //std::cout << "Ghost Hash  : 0x1737619D7D5C6C3D\n";
//#endif
  //// 3. 核心驗證：確保這兩個盤面的 Hash 絕對不會一樣！
  //CHECK_MESSAGE(
      //hash_A != hash_B, "CRITICAL BUG: Hash collision between Board A and Board B!");
  //// 4. 驗證幽靈 Hash 已死
  //CHECK(hash_A != 0x1737619D7D5C6C3DULL);
  //CHECK(hash_B != 0x1737619D7D5C6C3DULL);
//}
//#endif
