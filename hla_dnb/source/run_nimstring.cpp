#include "../include/Fixed_vector.hpp" // 引入 Fixed_vector 以備不時之需
#include "../include/Game_state.hpp"
#include "../include/Nimstring.hpp"
#include "../include/Nimstring_tt.hpp"
#include "../include/State_io.hpp"
#include "../include/subboard.hpp" // 替換掉 Stuckboard，直接依賴 subboard
#include <iostream>
#include <vector>
void print(Nimstring_result& ret) {
  std::cout << "global: " << ret.SG_value_all << "\n";
  std::cout << "comp sg: ";
  // 這裡的 for range loop 完全支援 Fixed_vector 或 std::vector
  for(auto sg: ret.SG_value) { std::cout << sg << ' '; }
  std::cout << "\n";
  std::cout << "win move: ";
  for(auto sg: ret.winning_moves) { std::cout << sg << ' '; }
  std::cout << "\n";
}
auto analyze_nimstring= [](const std::string& path) {
  // 24 = 512 MB
  // 25 = 1024
  // 26 = 2048
  Game_state st;
  // 1. 從給定路徑讀取棋盤狀態
  if(!State_io::load_state(st, path)) {
    std::cerr << "Failed to load state from: " << path << "\n";
    return;
  }
  // 2. 印出當前盤面
  game_logic::print_board(st);
  // 3. 直接使用 subboard 獲取所有獨立子棋局遮罩
  // 【修正】：改用 auto，自動接住 Fixed_vector<edge_t, MAX_SUBBOARD>
  auto comps= subboard::get_comps(st);
  // 4. 初始化置換表並執行 Nimstring 分析
  Nimstring_tt nim_tt(1 << 26);
  auto ret= Nimstring::analyze(st, comps, nim_tt);
  // 5. 輸出結果
  print(ret);
};
void test1() {
  analyze_nimstring("/media/hlajungo/D/linux/repo_my/dots_and_boxes/5x5_1lc.json");
  analyze_nimstring("/media/hlajungo/D/linux/repo_my/dots_and_boxes/5x5_2lc.json");
  analyze_nimstring("/media/hlajungo/D/linux/repo_my/dots_and_boxes/5x5_3lc.json");
  analyze_nimstring("/media/hlajungo/D/linux/repo_my/dots_and_boxes/5x5_4lc.json");
  analyze_nimstring("/media/hlajungo/D/linux/repo_my/dots_and_boxes/5x5_5lc.json");
  analyze_nimstring("/media/hlajungo/D/linux/repo_my/dots_and_boxes/5x5_1clc.json");
  analyze_nimstring("/media/hlajungo/D/linux/repo_my/dots_and_boxes/5x5_2clc.json");
  analyze_nimstring("/media/hlajungo/D/linux/repo_my/dots_and_boxes/5x5_3clc.json");
  analyze_nimstring("/media/hlajungo/D/linux/repo_my/dots_and_boxes/5x5_1sc_1lc.json");
  analyze_nimstring("/media/hlajungo/D/linux/repo_my/dots_and_boxes/5x5_1hclc_4lc.json");
  analyze_nimstring("/media/hlajungo/D/linux/repo_my/dots_and_boxes/5x5_2hclc_3lc.json");
  analyze_nimstring(
      "/media/hlajungo/D/linux/repo_my/dots_and_boxes/5x5_8sh_1hcsc_3csh.json");
}
void test11() {
  analyze_nimstring("/media/hlajungo/D/linux/repo_my/dots_and_boxes/3x3_2hclc_1lc.json");
}
// 模擬並提取 Nimstring 的必勝路徑
std::vector<int> extract_winning_path(Game_state st) {
  std::vector<int> path; // 測試函數的輸出保留 std::vector 無妨
  // 初始化置換表，整個模擬過程共用同一個以加速計算
  Nimstring_tt nim_tt(1 << 26);
  std::cout << "========== [Winning Path Simulation Start] ==========\n";
  while(!game_logic::is_terminal(st)) {
    game_logic::print_board(st);
    // 1. 直接使用 subboard 獲取所有獨立子棋局遮罩
    // 【修正】：改用 auto，自動接住 Fixed_vector
    auto comps= subboard::get_comps(st);
    // 2. 進行 Nimstring 分析
    auto ret= Nimstring::analyze(st, comps, nim_tt);
    int chosen_move= -1;
    int current_p= st.current_player;
    // 3. 根據 SG 值決定策略
    if(ret.SG_value_all != 0 && !ret.winning_moves.empty()) {
      // 處於 N-position (必勝態)：選擇第一條必勝步
      chosen_move= ret.winning_moves[0];
      std::cout << "[Controller] P" << (current_p + 1)
                << " plays winning move: " << chosen_move << " (Global SG was "
                << ret.SG_value_all << ")\n";
    } else {
      // 處於 P-position (必敗態)：對手已掌控局面，隨便選一個合法步
      edge_t moves_copy= game_logic::get_legal_moves(st);
      chosen_move= game_logic::pop_lsb(moves_copy);
      std::cout << "[Victim] P" << (current_p + 1)
                << " is trapped (Global SG = 0). Forced to play fallback move: "
                << chosen_move << "\n";
    }
    // 4. 執行移動並記錄
    path.push_back(chosen_move);
    int pts= game_logic::make_move(st, chosen_move);
    // 顯示連擊資訊
    if(pts > 0) {
      std::cout << "  -> Scored " << pts << " points! P" << (current_p + 1)
                << " gets a combo turn.\n";
    }
    std::cout << "-----------------------------------------------------\n";
  }
  // 終局結算
  game_logic::print_board(st);
  std::cout << "\n========== [Winning Path Simulation End] ==========\n";
  std::cout << "Extracted Path: ";
  for(int m: path) { std::cout << m << " "; }
  std::cout << "\n";
  return path;
}
// 測試用進入點
void test2() {
  Game_state st;
  // 可以選擇從空盤開始，或是從特定殘局載入
  // State_io::load_state(st, "your_board.json");
  std::vector<int> winning_path= extract_winning_path(st);
}
int main() {
  test11();
  return 0;
}
