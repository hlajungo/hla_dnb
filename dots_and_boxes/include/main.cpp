//#include "ai/basic_negamax.hpp"
//#include "ai/negamax.hpp"
// Note: 此版本似乎有問題，懶的改了，別用
//#include "ai/negamax_stuckboard.hpp"
//#include "ai/negamax_tt.hpp"
#include "ai/negamax_tt_v2.hpp"
//#include "ai/negamax_tt_v2_stuckboard.hpp"
//#include "ai/negamax_tt_v2_stuckboard_v2.hpp"
#include "ai/negamax_tt_v3_stuckboard_v2.hpp"
#include "ai/negamax_tt_v3_stuckboard_v2_isomorphic.hpp"
#include "ai/negamax_tt_v3_stuckboard_v2_isomorphic_v2.hpp"
#include "ai/negamax_tt_v3_stuckboard_v3_isomorphic_v2.hpp"
#include "game.hpp"
#include "nimstring.hpp"
#include "util.hpp"
#include <iostream>
/* Print Game_state detailed size
 */
void f0() {
  Game_state st;
  std::cout << sizeof(st.edges) << std::endl;
  std::cout << sizeof(st.boxes_captured) << std::endl;
  std::cout << sizeof(st.box_degrees) << std::endl;
  std::cout << sizeof(st.scores) << std::endl;
  std::cout << sizeof(st.current_player) << std::endl;
}
/* Trying json feature
 */
void f1() {
  Game_state st;
  bool is_gained_box;
  Game_logic::try_make_move(st, 0, is_gained_box);
  Game_logic::try_make_move(st, 3, is_gained_box);
  Game_logic::try_make_move(st, 5, is_gained_box);
  Game_logic::try_make_move(st, 7, is_gained_box);
  Game_logic::try_make_move(st, 56, is_gained_box);
  Game_logic::try_make_move(st, 57, is_gained_box);
  Game_logic::try_make_move(st, 58, is_gained_box);
  Game_logic::try_make_move(st, 59, is_gained_box);
  Game_logic::print_board(st);
  json j;
  Game_logic::to_json(st, j);
  std::string out= j.dump();
  std::cout << out;
  Game_state st2;
  Game_logic::from_json(j, st2);
  Game_logic::print_board(st2);
  //
  util::json_to_file(j, "./asd.json");
  util::file_to_json("./asd.json", j);
  Game_state st3;
  Game_logic::from_json(j, st3);
  Game_logic::print_board(st3);
}
/* Test Stuck Board
 */
void f5() {
  Game_state st;
  Game_logic::from_file("../../5x5_stuckboardv2.json", st);
  // 1. Print
  Game_logic::print_board(st);
  auto moves= Game_logic::get_legal_moves(st);
  // 2. Check Stuck Board
  auto is_stuck_board= Stuck_board_v2::is_stuck_board(st);
  std::cout << "is stuckboard:" << is_stuck_board << "\n";
  // 3.
  auto stats= Stuck_board_v2::get_stuck_board_stats(st, moves);
  Stuck_board_v2::print_stats(stats);
  // 4.
  //auto is_controller= Stuck_board_v2::get_controller(st, stats);
  //std::cout << "controller: " << is_controller << "\n";
  // 5.
  Stuck_board_v2_stats st2;
  bool controller;
  auto score= Stuck_board_v2::evaluate_stuck_board(st, moves, st2, controller);
  std::cout << "score : " << score << "\n";
}
const std::vector<int> ans_3x4_icelandic= { 2, 2, 2, 2, 0, 0, 2, 4, 2, 4, 4, 2, -1000000,
  -1000000, -1000000, -1000000, -1000000, 4, 0, 2, 2, -1000000, 4, 0, 2, 2, -1000000, 2,
  0, 0, 2 };
// 2. 實作 check 函數
void check(const std::vector<int>& v, const std::vector<int>& expected) {
  if(v.size() != expected.size()) {
    std::cout << "Incorrect (Size mismatch: got " << v.size() << ", expected "
              << expected.size() << ")\n";
    return;
  }
  for(size_t i= 0; i < v.size(); ++i) {
    if(v[i] != expected[i]) {
      std::cout << "Incorrect (Mismatch at index " << i << ": got " << v[i]
                << ", expected " << expected[i] << ")\n";
      return;
    }
  }
  std::cout << "Correct\n";
}
/* Test Nim
 */
void f8() {
  Game_state st;
  Game_logic::from_file("../../board_data/3x3_3longchain.json", st);
  Game_logic::print_board(st);
  auto moves= Game_logic::get_legal_moves(st);
  auto comps= Stuck_board_v2::get_all_components(st, moves);
  auto nim_value= Nimstring::evaluate_global_nim(st, comps);
  std::cout << "nim = " << nim_value << "\n";
  //auto tame= Nimstring::evaluate_tame_board_monolithic(st, comps);
  //std::cout << "tame = " << tame << "\n";
}
/* Test Stuck board v3
 */
/***/
//int depth= state.edges.size() - state.edges.count();
//std::cout << "depth: " << depth << "\n";
//Negamax_tt_v3_stuckboard_v2_isomorphic_v2<Monitor_stats> negamax(
//depth, std::pow(2, 27));
//auto search_result= negamax.get_best_score(state, true);
//negamax.print_search_result(search_result);
//negamax.get_stats().print();
/***/
void f9() {
  Game_state state;
  //Game_logic::from_file("../../board_data/5x5_2halfclosedshortchain_2closedshortchain_2halfclosedlongchain_2closedlongchain_1longchain.json", state);
  Game_logic::from_file("../../board_data/3x4_1hclc_1lc.json", state);
  Game_logic::print_board(state);
  auto moves= Game_logic::get_legal_moves(state);
  int current_diff=
      state.scores[state.current_player] - state.scores[!state.current_player];
  //int alpha= -INF;
  //int beta= INF;
  if(Stuck_board_v3::is_stuck_board(state)) {
    // 解析出所有的子棋局 (包含類型與長度)
    auto [comp_type, macro_chains]= Stuck_board_v3::extract_macro_chains(state, moves);
    //for(auto chain: macro_chains) { std::cout << chain.type << " " << chain.len << "\n"; }
    // 執行抽象遞迴並取得分數差額
    int stuck_board_score_diff= Stuck_board_v3::solve_stuck_board_macro2(macro_chains);
    // 寫入 TT 並立即返回最終分數
    int final_score= stuck_board_score_diff + current_diff;
    std::cout << "stuck board score: " << stuck_board_score_diff << "\n";
    std::cout << "final score: " << final_score << "\n";
  }
}
/* Test Stuck board v3 prune
 */
void f10() {
  Game_state state;
  //Game_logic::from_file("../../board_data/5x5_2halfclosedshortchain_2closedshortchain_2halfclosedlongchain_2closedlongchain_1longchain.json", state);
  Game_logic::from_file("../../board_data/3x4_1hclc_1lc.json", state);
  Game_logic::print_board(state);
  auto moves= Game_logic::get_legal_moves(state);
  //int current_diff=
  //state.scores[state.current_player] - state.scores[!state.current_player];
  // 解析出所有的子棋局 (包含類型與長度)
  auto [comp_type, macro_chains]= Stuck_board_v3::extract_macro_chains(state, moves);
  for(auto move: moves) { std::cout << move << " "; }
  std::cout << "\n";
  Stuck_board_v3::stuck_board_prune(state, comp_type, moves);
  for(auto move: moves) { std::cout << move << " "; }
  std::cout << "\n";
}
/* Run get_best_move from file
 */
void f7() {
  Game_state st;
  //Game_logic::from_file("../../board_data/3x4_icelandic.json", st);
  //Game_logic::from_file("../../board_data/5x5_4loop_3longchain.json", st);
  //st.current_player= 0;
  Game_logic::print_board(st);
  int depth= st.edges.size() - st.edges.count();
  //Negamax_tt_v2<Timing_stats> negamax(depth, std::pow(2, 27));
  //Negamax_tt_v3_stuckboard_v3_isomorphic_v2<Timing_stats> negamax(depth, std::pow(2, 27));
  Negamax_tt_v3_stuckboard_v3_isomorphic_v2<Monitor_stats> negamax(
      depth, std::pow(2, 27));
  // Note: param1 false = not find all score
  auto search_result= negamax.get_best_score(st, false);
  //auto search_result= negamax.get_all_move_values(st);
  //for(auto s: search_result) { std::cout << s << " "; }
  negamax.print_search_result(search_result);
  negamax.get_stats().print();
  //for(size_t i= 0; i < vals.size(); ++i) {
  //std::cout << i << ":" << vals[i] << std::endl;
  //}
  // 在印出結果後，呼叫 check 函數進行驗證
  //check(vals, ans_3x4_icelandic);
  //negamax.get_stats().print_stuck_board_stats();
}
int main() { f7(); }
