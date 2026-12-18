#pragma once
#include <Game_state.hpp>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
// ==========================================
// 參數設定
// ==========================================
// 假設 AI 扮演 Player 2 (後手)
// Game_state 中: P1 index=0, P2 index=1
// Game_state::get_winner() 中: P1=1, P2=2
constexpr bool AI_PLAYER_IDX= 1; // 用於 state.current_player 判斷
constexpr int AI_WINNER_ID= 2;   // 用於 get_winner() 判斷
constexpr double UCT_C= 1.414;
// 隨機數生成器 (建議放在 cpp 或用 static/inline 避免多重定義，這裡為了單檔方便使用 inline)
inline std::mt19937& get_rng() {
  static std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());
  return rng;
}
class Basic_MCTS_node {
public:
  Basic_MCTS_node* parent;
  std::vector<std::unique_ptr<Basic_MCTS_node>> children;
  Game_state state;
  int move_from_parent;
  std::vector<int> untried_moves;
  int visits;
  double wins; // 對 AI 而言的勝場數累積
  Basic_MCTS_node(const Game_state& s, int move, Basic_MCTS_node* p)
      : parent(p), state(s), move_from_parent(move), visits(0), wins(0.0) {
    untried_moves= Game_logic::get_legal_moves(state);
  }
  // UCT Selection
  Basic_MCTS_node* uct_select_child() {
    Basic_MCTS_node* best= nullptr;
    double best_score= -1e9;
    for(auto& child: children) {
      // UCT 公式: WinRate + C * sqrt(ln(ParentVisits) / ChildVisits)
      // 防止除以 0
      double exploration=
          UCT_C * std::sqrt(std::log(visits + 1) / (child->visits + 1e-6));
      double ai_win_rate= child->wins / (child->visits + 1e-6);
      double uct_value;
      // 判斷當前節點是誰的回合，來決定選路策略
      // 如果當前是 AI 的回合，AI 會選擇對自己勝率最高的
      if(state.current_player == AI_PLAYER_IDX) {
        uct_value= ai_win_rate + exploration;
      } else {
        // 如果是對手的回合，對手會選擇對 AI 最不利的 (即對手勝率最高)
        // 從 AI 勝率反推對手勝率
        double human_win_rate= 1.0 - ai_win_rate;
        uct_value= human_win_rate + exploration;
      }
      if(uct_value > best_score) {
        best_score= uct_value;
        best= child.get();
      }
    }
    return best;
  }
  // Expansion
  Basic_MCTS_node* expand() {
    if(untried_moves.empty()) return nullptr;
    // 隨機選一個未嘗試的步
    // 優化：這裡可以用 std::uniform_int_distribution 取代 rand()
    std::uniform_int_distribution<int> dist(0, untried_moves.size() - 1);
    int idx= dist(get_rng());
    int move= untried_moves[idx];
    // Remove from untried (swap with back and pop)
    untried_moves[idx]= untried_moves.back();
    untried_moves.pop_back();
    Game_state next_state= state;
    Game_logic::make_move(next_state, move);
    auto child= std::make_unique<Basic_MCTS_node>(next_state, move, this);
    Basic_MCTS_node* ptr= child.get();
    children.push_back(std::move(child));
    return ptr;
  }
  // Simulation (Rollout)
  int simulate() {
    Game_state sim_state= state; // Copy is fast now (pod-like 40 bytes)
    // 為了極致效能，可以避免重複建立 vector
    // 但這裡先維持邏輯清晰
    while(!Game_logic::is_terminal(sim_state)) {
      std::vector<int> moves= Game_logic::get_legal_moves(sim_state);
      // Heuristic Optimization:
      // 在模擬階段，如果發現有能吃(關)的格子，應該優先吃 (Greedy Rollout)
      // 這會顯著提升 Dots and Boxes 的 MCTS 強度
      //int best_sim_move= -1;
      // 簡單檢查是否有讓 degree 變 4 的步 (需要遍歷 moves)
      // 為了不拖慢速度，這裡暫時維持純隨機。
      // 若要加速收斂，建議在這裡加入 "若有得分機會必得分" 的邏輯。
      std::uniform_int_distribution<int> dist(0, moves.size() - 1);
      int move= moves[dist(get_rng())];
      Game_logic::make_move(sim_state, move);
    }
    return Game_logic::get_winner(sim_state);
  }
  // Backpropagation
  void backpropagate(int winner) {
    visits++;
    if(winner == AI_WINNER_ID) {
      wins+= 1.0;
    } else if(winner == 0) {
      // 平手懲罰：視策略而定，0.5 是標準，0.0 或負分是為了鼓勵求勝
      wins+= 0.5;
    } else {
      // 對手贏，加 0 分
    }
    if(parent) parent->backpropagate(winner);
  }
};
class Basic_MCTS {
public:
  int mcts_time_ms;
  Basic_MCTS(int mcts_time_ms= 2000) { this->mcts_time_ms= mcts_time_ms; }
  int get_best_move(const Game_state& root_state) {
    // 建立根節點
    auto root= std::make_unique<Basic_MCTS_node>(root_state, -1, nullptr);
    auto start_time= std::chrono::steady_clock::now();
    int iterations= 0;
    while(true) {
      // 時間控制
      auto now= std::chrono::steady_clock::now();
      if(std::chrono::duration_cast<std::chrono::milliseconds>(now - start_time).count() >
          mcts_time_ms) {
        break;
      }
      Basic_MCTS_node* node= root.get();
      // 1. Selection
      while(node->untried_moves.empty() && !node->children.empty()) {
        node= node->uct_select_child();
      }
      // 2. Expansion
      if(!node->untried_moves.empty()) { node= node->expand(); }
      // 3. Simulation
      // 如果 expansion 後是終局，直接取 winner，否則跑 simulate
      int winner;
      if(Game_logic::is_terminal(node->state)) {
        winner= Game_logic::get_winner(node->state);
      } else {
        winner= node->simulate();
      }
      // 4. Backpropagation
      node->backpropagate(winner);
      iterations++;
    }
    std::cout << "AI (MCTS) simulated " << iterations << " games." << std::endl;
    // 選擇 Robust Child (訪問次數最多)
    int best_move= -1;
    int max_visits= -1;
    double best_winrate= -1;
    for(const auto& child: root->children) {
      if(child->visits > max_visits) {
        max_visits= child->visits;
        best_move= child->move_from_parent;
        best_winrate= child->wins / (child->visits + 1e-6);
      }
    }
    std::cout << "AI win rate estimation: " << (best_winrate * 100.0) << "%" << std::endl;
    return best_move;
  }
  std::vector<int> get_all_move_values(const Game_state&) { return {}; }
};
