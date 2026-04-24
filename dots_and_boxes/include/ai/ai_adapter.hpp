#pragma once
#include "basic_mcts.hpp"
#include "basic_negamax.hpp"
#include "game.hpp"
#include "negamax.hpp"
#include "negamax_tt.hpp"
// The only file outside will include, after including, all ai is available.
// 1. 定義通用的 AI 介面
class AI_Interface {
public:
  virtual ~AI_Interface()= default;
  virtual int get_best_move(const Game_state& state)= 0;
  virtual std::string get_name() const= 0;
  virtual std::vector<int> get_all_move_values(const Game_state& state)= 0;
};
// 2. 定義模板適配器 (Magic Wrapper)
// 這讓任何擁有 get_best_move 的類別都能直接變身為 AI_Interface
template<typename T> class AI_Adapter: public AI_Interface {
  T ai_instance; // 持有具體的 AI 物件 (Negamax 或 MCTS)
  std::string ai_name;
public:
  // 支援 Move Semantics，高效轉移 AI 物件所有權
  AI_Adapter(T&& ai, const std::string& name)
      : ai_instance(std::move(ai)), ai_name(name) {}
  int get_best_move(const Game_state& state) override {
    return ai_instance.get_best_move(state);
  }
  std::string get_name() const override { return ai_name; }
  std::vector<int> get_all_move_values(const Game_state& state) override {
    return ai_instance.get_all_move_values(state);
  }
};
