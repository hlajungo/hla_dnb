#pragma once
#include "hla_dnb/core/position.hpp"
#include <exception>
#include <iostream>
#include <string>
#include <vector>
namespace hla_dnb::ai {
// ==========================================
// 1. 基礎結構與例外定義
// ==========================================
#pragma pack(push, 1) // 嚴格執行 1 byte 對齊
struct Binary_record {
  core::edge_t edge_mask; // 8 byte
  int16_t relative_score; // 2 byte
  int16_t eval_score;     // 2 byte
  int8_t depth;           // 1 byte
  // 使用位元欄位將多個標籤壓縮進 1 個 byte
  uint8_t current_player : 1;
  uint8_t bound_type : 2;
  // 該 byte 還剩下 5 bit 未使用
  Binary_record()= default;
  Binary_record(const core::Position& st, int eval, int d, int bound) {
    this->edge_mask= st.edges;
    this->relative_score= st.relative_score;
    this->eval_score= static_cast<int16_t>(eval);
    this->depth= static_cast<int8_t>(d);
    this->current_player= st.current_player;
    this->bound_type= static_cast<uint8_t>(bound);
  }
};
#pragma pack(pop)
struct Timeout_exception: public std::exception {
  const char* what() const noexcept override { return "Time limit exceeded"; }
};
// ==========================================
// 2. 搜尋結果結構與輸出工具
// ==========================================
struct Search_result {
  int best_move;
  int best_score;
  std::vector<int> all_move_scores; // 儲存所有合法步的分數
  std::vector<int> best_path;       // PV 路徑
};
// 輔助排版函式 (內部使用)
namespace detail {
inline std::string center_pad(const std::string& s, int width) {
  int padding= width - static_cast<int>(s.length());
  if(padding <= 0) return s;
  int left= padding / 2;
  int right= padding - left;
  return std::string(left, ' ') + s + std::string(right, ' ');
}
inline std::string left_pad(const std::string& s, int width) {
  int padding= width - static_cast<int>(s.length());
  if(padding <= 0) return s;
  return s + std::string(padding, ' ');
}
inline std::string format_score(int score) {
  if(score <= -99999) return "--";
  return std::to_string(score);
}
inline std::string format_order(int order) {
  if(order == -1) return "--";
  return std::to_string(order);
}
} // namespace detail
// 輔助印出函式 (ASCII 棋盤視覺化版)
inline void print_search_result(const Search_result& result) {
  std::cout << "=== Search Result ===\n"
            << "Best Move   : " << result.best_move << "\n"
            << "Best Score  : " << result.best_score << "\n"
            << "Best Path   : ";
  if(!result.best_path.empty()) std::cout << result.best_path[0];
  for(size_t i= 1; i < result.best_path.size(); ++i) {
    std::cout << " -> " << result.best_path[i];
  }
  std::cout << "\n\nMove Scores Map:\n";
  for(int r= 0; r <= core::BOARD_H; ++r) {
    for(int c= 0; c < core::BOARD_W; ++c) {
      int h_idx= r * core::BOARD_W + c;
      std::cout << "+"
                << detail::center_pad(
                       detail::format_score(result.all_move_scores[h_idx]), 7);
    }
    std::cout << "+\n";
    if(r < core::BOARD_H) {
      for(int c= 0; c <= core::BOARD_W; ++c) {
        int v_idx= core::NUM_H_EDGES + r * (core::BOARD_W + 1) + c;
        std::cout << detail::left_pad(
            detail::format_score(result.all_move_scores[v_idx]), 8);
      }
      std::cout << "\n";
    }
  }
  std::cout << "---------------------\n";
}
inline void print_board_best_path(const Search_result& result) {
  std::vector<int> path_order(core::NUM_EDGES, -1);
  for(size_t i= 0; i < result.best_path.size(); ++i) {
    path_order[result.best_path[i]]= static_cast<int>(i);
  }
  std::cout << "\nBest Path Order Map:\n";
  for(int r= 0; r <= core::BOARD_H; ++r) {
    for(int c= 0; c < core::BOARD_W; ++c) {
      int h_idx= r * core::BOARD_W + c;
      std::cout << "+" << detail::center_pad(detail::format_order(path_order[h_idx]), 7);
    }
    std::cout << "+\n";
    if(r < core::BOARD_H) {
      for(int c= 0; c <= core::BOARD_W; ++c) {
        int v_idx= core::NUM_H_EDGES + r * (core::BOARD_W + 1) + c;
        std::cout << detail::left_pad(detail::format_order(path_order[v_idx]), 8);
      }
      std::cout << "\n";
    }
  }
  std::cout << "---------------------\n";
}
} // namespace hla_dnb::ai
// ==========================================
// 3. 載入所有 AI 實作 (透過編譯期巨集 AI_CLASS 實例化)
// ==========================================
#include "hla_dnb/ai/negamax_tt.hpp"
#include "hla_dnb/ai/negamax_tt_sd2.hpp"
