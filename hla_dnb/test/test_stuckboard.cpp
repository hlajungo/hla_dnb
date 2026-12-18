//#include "../include/Fixed_vector.hpp" // 確保引入 Fixed_vector
//#include "../include/Game_state.hpp"
//#include "../include/State_io.hpp"
//#include "../include/Stuckboard.hpp"
//#include "../include/subboard.hpp"
//#include <doctest/doctest.h>
//#include <filesystem> // 引入 C++17 檔案系統函式庫
//#include <string>
//#include <vector>
//// 利用 __FILE__ 巨集在編譯期獲取此檔案的絕對路徑，並擷取其所在的目錄
//inline const std::filesystem::path THIS_FILE_DIR=
    //std::filesystem::path(__FILE__).parent_path();
//// 宣告預期結果的資料結構
//struct Expected_Result {
  //int expected_score;
  //std::vector<std::pair<BOX_TYPE, int>> expected_chains;
//};
//// 輔助函數：執行單一檔案的測試與斷言，移除不必要的列印輸出
//void run_stuck_board_scaffold(
    //const std::string& filepath, const Expected_Result& expected) {
  //// 將相對路徑與當前檔案目錄結合成絕對路徑
  //std::filesystem::path abs_filepath= THIS_FILE_DIR / filepath;
  //Game_state st;
  //// 載入盤面
  //auto ret= State_io::load_state(st, abs_filepath.string());
  //REQUIRE_MESSAGE(ret, "FILE ERROR: Failed to load " << abs_filepath.string());
  //// 1. 取得所有獨立子棋局 (改用 auto 接收 Fixed_vector)
  //auto comps= subboard::get_comps(st);
  //// 2. 轉換為 Macro_chain (這裡的 chains 現在是 Fixed_vector)
  //auto [ct, chains]= Stuck_board::extract_macro_chains(st, comps);
  //// 3. 檢查 Chains 的數量
  //CHECK_MESSAGE(chains.size() == expected.expected_chains.size(),
      //"Chain count mismatch in file: " << filepath);
  //// 4. 計算分數 (注意：此函數會把 chains 原地排序)
  //int score= Stuck_board::solve_stuck_board_macro2(chains);
  //CHECK_MESSAGE(score == expected.expected_score,
      //"Score mismatch in file: " << filepath << " (Got " << score << ", Expected "
                                 //<< expected.expected_score << ")");
  //// 5. 檢查各個 Chain 的詳細屬性
  //std::vector<Macro_chain> expected_chains_sorted;
  //for(const auto& pair: expected.expected_chains) {
    //expected_chains_sorted.push_back({ pair.first, pair.second });
  //}
  //std::sort(expected_chains_sorted.begin(), expected_chains_sorted.end(),
      //[](const Macro_chain& a, const Macro_chain& b) { return a.type > b.type; });
  //for(size_t i= 0; i < std::min(chains.size(), expected_chains_sorted.size()); ++i) {
    //CHECK_MESSAGE(chains[i].type == expected_chains_sorted[i].type,
        //"Chain Type mismatch at index " << i << " in file: " << filepath);
    //CHECK_MESSAGE(chains[i].len == expected_chains_sorted[i].len,
        //"Chain Length mismatch at index " << i << " in file: " << filepath);
  //}
//}
//#if BOARD_W == 5 && BOARD_H == 5
//// 僅在 5x5 盤面下編譯此測試
//TEST_CASE("Stuck_board extraction and evaluation (5x5)") {
  //// 建立對照表，將檔案路徑映射到預期的測試結果
  //std::map<std::string, Expected_Result> test_cases= {
    //{ "test_data/5x5_1clc.json", { 5, { { BOX_TYPE::CLOSED_LONG_CHAIN, 5 } } } },
    //{ "test_data/5x5_1sc_1lc.json",
        //{ 3, { { BOX_TYPE::SHORT_CHAIN_1BOX, 1 }, { BOX_TYPE::LONG_CHAIN, 4 } } } },
    //{ "test_data/5x5_2lc.json",
        //{ -6, { { BOX_TYPE::LONG_CHAIN, 5 }, { BOX_TYPE::LONG_CHAIN, 5 } } } },
    //{ "test_data/5x5_4lc.json",
        //{ -8, { { BOX_TYPE::LONG_CHAIN, 5 }, { BOX_TYPE::LONG_CHAIN, 5 },
                  //{ BOX_TYPE::LONG_CHAIN, 5 }, { BOX_TYPE::LONG_CHAIN, 5 } } } },
    //{ "test_data/5x5_1hclc_4lc.json",
        //{ 9, { { BOX_TYPE::HALF_CLOSED_LONG_CHAIN, 5 }, { BOX_TYPE::LONG_CHAIN, 5 },
                 //{ BOX_TYPE::LONG_CHAIN, 5 }, { BOX_TYPE::LONG_CHAIN, 5 },
                 //{ BOX_TYPE::LONG_CHAIN, 5 } } } },
    //{ "test_data/5x5_2clc.json", { 10, { { BOX_TYPE::CLOSED_LONG_CHAIN, 5 },
                                           //{ BOX_TYPE::CLOSED_LONG_CHAIN, 5 } } } },
    //{ "test_data/5x5_3clc.json",
        //{ 15, { { BOX_TYPE::CLOSED_LONG_CHAIN, 5 }, { BOX_TYPE::CLOSED_LONG_CHAIN, 5 },
                  //{ BOX_TYPE::CLOSED_LONG_CHAIN, 5 } } } },
    //{ "test_data/5x5_5lc.json",
        //{ -9, { { BOX_TYPE::LONG_CHAIN, 5 }, { BOX_TYPE::LONG_CHAIN, 5 },
                  //{ BOX_TYPE::LONG_CHAIN, 5 }, { BOX_TYPE::LONG_CHAIN, 5 },
                  //{ BOX_TYPE::LONG_CHAIN, 5 } } } },
    //{ "test_data/5x5_1lc.json", { -5, { { BOX_TYPE::LONG_CHAIN, 5 } } } },
    //{ "test_data/5x5_2hclc_3lc.json",
        //{ 13, { { BOX_TYPE::HALF_CLOSED_LONG_CHAIN, 5 },
                  //{ BOX_TYPE::HALF_CLOSED_LONG_CHAIN, 5 }, { BOX_TYPE::LONG_CHAIN, 5 },
                  //{ BOX_TYPE::LONG_CHAIN, 5 }, { BOX_TYPE::LONG_CHAIN, 5 } } } },
    //{ "test_data/5x5_3lc.json",
        //{ -7, { { BOX_TYPE::LONG_CHAIN, 5 }, { BOX_TYPE::LONG_CHAIN, 5 },
                  //{ BOX_TYPE::LONG_CHAIN, 5 } } } },
    //{ "test_data/5x5_8sh_1hcsc_3csh.json",
        //{ 11,
            //{ { BOX_TYPE::SHORT_CHAIN_1BOX, 1 }, { BOX_TYPE::SHORT_CHAIN_2BOX, 2 },
                //{ BOX_TYPE::SHORT_CHAIN_2BOX, 2 }, { BOX_TYPE::SHORT_CHAIN_2BOX, 2 },
                //{ BOX_TYPE::SHORT_CHAIN_2BOX, 2 }, { BOX_TYPE::SHORT_CHAIN_2BOX, 2 },
                //{ BOX_TYPE::SHORT_CHAIN_2BOX, 2 }, { BOX_TYPE::SHORT_CHAIN_2BOX, 2 },
                //{ BOX_TYPE::HALF_CLOSED_SHORT_CHAIN, 1 },
                //{ BOX_TYPE::CLOSED_SHORT_CHAIN, 3 }, { BOX_TYPE::CLOSED_SHORT_CHAIN, 3 },
                //{ BOX_TYPE::CLOSED_SHORT_CHAIN, 3 } } } }
  //};
  //for(const auto& [filepath, expected]: test_cases) {
    //SUBCASE(filepath.c_str()) { run_stuck_board_scaffold(filepath, expected); }
  //}
//}
//#endif
