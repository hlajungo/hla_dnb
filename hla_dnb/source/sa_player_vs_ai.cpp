//#include "mtcs_dots_and_boxes.hpp"
//int main() {
//std::srand(std::time(nullptr));
//Game_state game;
//std::cout << "=== Dots and Boxes (5x5 Boxes) ===\n";
//std::cout << "Player 1: You (A)\nPlayer 2: AI (B)\n";
//std::cout << "Input format: 'h r c' (Horizontal row col) or 'v r c' "
//"(Vertical row col)\n";
//std::cout << "Example: 'h 0 0' is top-left horizontal edge.\n\n";
//while(!game.is_terminal()) {
//print_board(game);
//if(game.current_player == 1) {
//// 人類玩家
//int move_idx= -1;
//while(true) {
//std::cout << "Your move (e.g., 'h 0 0' or 'v 0 0'): ";
//char type;
//int r, c;
//if(!(std::cin >> type >> r >> c)) {
//std::cin.clear();
//std::cin.ignore(1000, '\n');
//continue;
//}
//int t= (type == 'v' || type == 'V') ? 1 : 0;
//move_idx= Game_state::coords_to_idx(t, r, c);
//if(move_idx >= 0 && move_idx < NUM_EDGES && !game.edges[move_idx]) { break; }
//std::cout << "Invalid move or edge taken. Try again.\n";
//}
//bool extra_turn= game.make_move(move_idx);
//if(extra_turn && !game.is_terminal()) {
//std::cout << "Box closed! You get another turn.\n";
//}
//} else {
//// AI 玩家
//std::cout << "AI is thinking...\n";
//MCTS mcts;
//int best_move= mcts.get_best_move_mcts(game);
//Move m= Game_state::idx_to_move(best_move);
//std::cout << "AI plays: " << (m.is_vertical ? "v " : "h ") << m.r << " " << m.c
//<< "\n";
//bool extra_turn= game.make_move(best_move);
//if(extra_turn && !game.is_terminal()) {
//std::cout << "AI closed a box! AI gets another turn.\n";
//}
//}
//}
//print_board(game);
//int winner= game.get_winner();
//if(winner == 0)
//std::cout << "Game Over! It's a Tie!\n";
//else if(winner == 1)
//std::cout << "Game Over! You Win!\n";
//else
//std::cout << "Game Over! AI Wins!\n";
//return 0;
//}
