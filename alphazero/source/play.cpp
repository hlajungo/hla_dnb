#include "../include/Inference_queue.hpp"
#include "../include/Mcts_az.hpp"
#include "../include/Onnx_network.hpp"
#include <Game_state.hpp>
#include <iostream>
#include <memory>
#include <vector>
int main() {
  std::cout << "載入神經網路模型 (best.onnx)...\n";
  auto nn= std::make_shared<Onnx_network>("best.onnx");
  // 實戰對弈只需要 batch_size = 1
  auto queue= std::make_shared<Inference_queue>(nn, 1);
  // 設定 MCTS 參數: PUCT = 1.0, 模擬次數 = 800 (可依硬體調整)
  Mcts_az mcts(queue, 1.0f, 800);
  Game_state state;
  while(!game_logic::is_terminal(state)) {
    std::cout << "=================================\n";
    // 如果你有實作印出盤面的函式，可以在這裡呼叫，例如： game_logic::print_board(state);
    game_logic::print_board(state);
    std::cout << "當前玩家: "
              << (state.current_player == 0 ? "Player 1 (人類)" : "Player 2 (AI)")
              << "\n";
    if(state.current_player == 0) {
      int move_idx= -1;
      edge_t legal_moves= game_logic::get_legal_moves(state);
      while(true) {
        std::cout << "請輸入要下的邊線編號 (0-59): ";
        std::cin >> move_idx;
        // 檢查輸入是否在合法範圍且該位置尚未被佔用
        if(move_idx >= 0 && move_idx < 60 && (legal_moves & (1ULL << move_idx))) {
          break;
        }
        std::cout << "無效的著手，請重新輸入。\n";
      }
      game_logic::make_move(state, move_idx);
    } else {
      std::cout << "AI 思考中...\n";
      std::vector<float> policy= mcts.search(state);
      int best_move= -1;
      float best_prob= -1.0f;
      for(int i= 0; i < 60; ++i) {
        if(policy[i] > best_prob) {
          best_prob= policy[i];
          best_move= i;
        }
      }
      std::cout << "AI 選擇了邊線: " << best_move << " (機率: " << best_prob << ")\n";
      game_logic::make_move(state, best_move);
    }
  }
  std::cout << "=================================\n";
  int winner= game_logic::get_winner(state);
  if(winner == 0) {
    std::cout << "遊戲結束: 平手！\n";
  } else {
    std::cout << "遊戲結束: Player " << winner << " 獲勝！\n";
  }
  return 0;
}
