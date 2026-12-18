//#include "../include/subboard.hpp"
//#include <doctest/doctest.h>
//// 僅在 3x3 盤面下編譯與執行的測試
//#if BOARD_W == 3 && BOARD_H == 3
//TEST_CASE("Subboard get_comps behavior on 3x3 board") {
  //Game_state st;
  //SUBCASE("Empty board should have 1 component") {
    //// 空盤面，所有格子相連，應該只有一個連通區塊
    //auto comps= subboard::get_comps(st);
    //CHECK(comps.size() == 1);
    //// 該區塊的遮罩應該是所有合法邊取反 (因為要求區塊內的邊為 0，非區塊的邊為 1)
    //// 空盤面下，所有合法邊都在區塊內，所以結果應該剛好等於 ~VALID_EDGES_MASK
    //CHECK((comps[0] & game_logic::VALID_EDGES_MASK) == 0);
  //}
  //SUBCASE("Board divided into two components by a vertical line") {
    //// 在中間畫一條完整的縱線，將盤面切成左右兩半
    //// 3x3 盤面中，c=1 或 c=2 的縱線可以切斷盤面
    //game_logic::set_ver_edge_col(st, 1);
    //game_logic::set_ver_edge_col(st, 2);
    //auto comps= subboard::get_comps(st);
    //// 盤面被切斷，應該要產生多個連通區塊
    //// 注意：被畫上的邊本身不屬於任何未下邊的連通區塊
    //CHECK(comps.size() > 1);
  //}
  //SUBCASE("Isolate a single box") {
    //// 畫出左上角格子的右邊和下邊，將其隔離
    //// (0,0) 的右邊是縱向邊 (0,1)，下邊是橫向邊 (1,0)
    //// 由於左邊和上邊原本就是盤面邊界，這樣會把 (0,0) 的未下邊封閉
    //game_logic::set_bit(st.edges, game_logic::move_to_edge(1, 0, false));
    //game_logic::set_bit(st.edges, game_logic::move_to_edge(0, 1, true));
    //auto comps= subboard::get_comps(st);
    //// 至少會有兩個連通區塊：一個是左上角獨立的，另一個是剩下的盤面
    //CHECK(comps.size() == 2);
  //}
//}
//#endif
