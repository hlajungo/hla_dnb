#pragma once
#include "Game_state.hpp"
#include "ai_global.hpp" // 引入 Search_result 的定義
#include <memory>        // 引入 std::unique_ptr
#include <string>
#include <utility>
// 1. 定義通用的 AI 介面
class Ai_interface {
public:
  virtual ~Ai_interface()= default;
  // 標準搜索介面，回傳包含 best_move 與所有分數的 Search_result
  virtual ai_global::Search_result get_search_result(
      const Game_state& state, int depth_limit, bool find_all_scores= false)= 0;
  virtual std::string get_name() const= 0;
};
// 2. 定義模板適配器 (Magic Wrapper)
template<typename T> class Ai_adapter: public Ai_interface {
  std::unique_ptr<T> ai_instance; // 改用指標管理，徹底避開物件的 Copy/Move 限制
  std::string ai_name;
public:
  // 接收 unique_ptr，高效轉移指標所有權
  Ai_adapter(std::unique_ptr<T> ai, const std::string& name)
      : ai_instance(std::move(ai)), ai_name(name) {}
  // 轉發給內部實體 (改用 -> 存取)
  ai_global::Search_result get_search_result(
      const Game_state& state, int depth_limit, bool find_all_scores= false) override {
    return ai_instance->get_search_result(state, depth_limit, find_all_scores);
  }
  std::string get_name() const override { return ai_name; }
};
