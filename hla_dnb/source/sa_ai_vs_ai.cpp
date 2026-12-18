//#include "alphabeta.hpp"
//#include "mcts.hpp"
//int main() {
  //// 初始化隨機種子
  //std::srand(std::time(nullptr));
  //Game_state game;
  //std::cout << "=== Dots and Boxes (AI vs AI Demo) ===\n";
  //std::cout << "Player 1: AI 1\n";
  //std::cout << "Player 2: AI 2\n";
  //std::cout << "Board Size: " << BOARD_W << "x" << BOARD_H << " Boxes\n";
  //std::cout << "--------------------------------------\n";
  //int turn_count= 1;
  //// 遊戲主迴圈
  //while(!game.is_terminal()) {
    //int current_p= game.current_player;
    //std::string p_name= (current_p == 0) ? "AI 1" : "AI 2";
    //std::cout << "\n[Turn " << turn_count << "] " << p_name << " is thinking...\n";
    //int best_move;
    //if(current_p == 0) {
      //MCTS mcts(2000);
      //best_move= mcts.get_best_move(game);
    //} else {
      //Alphabeta ab(5);
      //best_move= ab.get_best_move(game);
    //}
    //// 取得移動的可讀座標
    //Move m= Game_state::idx_to_move(best_move);
    //// 執行移動
    //bool extra_turn= game.make_move(best_move);
    //// 顯示移動資訊
    //std::cout << ">>> " << p_name
              //<< " plays: " << (m.is_vertical ? "Vertical " : "Horizontal ") << m.r << " "
              //<< m.c << "\n";
    //// 如果獲得額外回合，提示一下
    //if(extra_turn && !game.is_terminal()) {
      //std::cout << "!!! " << p_name << " closed a box and gets another turn! !!!\n";
    //} else {
      //// 只有換手時才增加回合計數 (可選，看你喜歡怎麼計數)
      //turn_count++;
    //}
    //// 顯示盤面
    //print_board(game);
  //}
  //// 遊戲結束結算
  //std::cout << "\n======================================\n";
  //std::cout << "           GAME OVER\n";
  //std::cout << "======================================\n";
  //std::cout << "Final Score:\n";
  //std::cout << "AI Alpha (P1): " << game.scores[0] << "\n";
  //std::cout << "AI Beta  (P2): " << game.scores[1] << "\n";
  //int winner= game.get_winner();
  //if(winner == 0)
    //std::cout << "Result: It's a Tie!\n";
  //else if(winner == 1)
    //std::cout << "Result: AI Alpha Wins!\n";
  //else
    //std::cout << "Result: AI Beta Wins!\n";
  //return 0;
//}
