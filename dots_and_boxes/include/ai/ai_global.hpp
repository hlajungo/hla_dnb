#pragma once
#include <vector>
struct Search_result {
  int best_move;
  int best_score; // 原本你寫在 struct 外面但有用到
  std::vector<int>
      all_move_scores; // 儲存所有合法步的分數 (對應原本的 get_all_move_values)
  std::vector<int> best_path; // PV 路徑
};
