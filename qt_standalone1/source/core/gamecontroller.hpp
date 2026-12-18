#pragma once
// Qt
#include <QtConcurrent/QtConcurrent>
#include <QtCore/QMetaObject>
#include <QtCore/QObject>
#include <cmath>
// dots and boxes
#include <Game_state.hpp>
#include <ai/ai_adapter.hpp>
class Game_controller: public QObject {
  Q_OBJECT
public:
  // 遊戲核心數據
  Game_state game;
  std::vector<Game_state> game_record;
  std::vector<int> edge_record;
  // 玩家與 AI 管理
  std::unique_ptr<Ai_interface> players[2];
  QString player_names[2];
  bool is_ai_thinking= false;
public:
  explicit Game_controller(QObject* parent= nullptr): QObject(parent) {
    player_names[0]= "P1 Human";
    player_names[1]= "P2 Human";
    // 內部信號連接：當 AI 思考完畢，觸發走步邏輯
    // 使用 QueuedConnection 確保從 AI 執行緒安全回到主執行緒
    connect(this, &Game_controller::ai_move_finished, this,
        &Game_controller::on_ai_move_finished, Qt::QueuedConnection);
    game_record.push_back(game);
  }
  // 設定 AI (Unique Ptr 版本 - 給 Factory 用)
  void set_ai_player(int player_idx, std::unique_ptr<Ai_interface> ai_object) {
    if(player_idx < 0 || player_idx > 1) return;
    QString ai_name= QString::fromStdString(ai_object->get_name());
    players[player_idx]= std::move(ai_object);
    update_player_name(player_idx, ai_name);
  }
  // 設定人類
  void set_human_player(int player_idx) {
    if(player_idx < 0 || player_idx > 1) return;
    players[player_idx]= nullptr;
    update_player_name(player_idx, "Human");
  }
  // 獲取當前狀態 (給 Solver 用)
  Game_state get_current_state() const { return game; }
public slots:
  // --- 輸入槽 (由外部 View 連接進來) ---
  // 當使用者點擊棋盤上的邊時呼叫此函數
  void on_user_edge_clicked(int edge) {
    if(is_ai_thinking || game_logic::is_terminal(game)) { return; }
    // 如果當前是 AI 回合，忽略人類點擊
    if(players[game.current_player] != nullptr) { return; }
    execute_move(edge);
  }
  // 執行走步 (包含 AI 和人類)
  void execute_move(int edge) {
    bool is_gained_box;
    bool ret= game_logic::try_make_move(game, edge, is_gained_box);
    if(!ret) return; // 無效移動
    // 1. 記錄是誰下的 (用於顯示訊息)
    int mover= is_gained_box ? game.current_player : !game.current_player;
    QString move_str= QString::fromStdString(game_logic::edge_to_move(edge).to_str());
    QString msg= QString("%1 played edge %2").arg(player_names[mover]).arg(move_str);
    // 2. 發送信號通知 UI 更新
    emit log_message(msg);
    // Game_state 沒紀錄下棋者, 不知道下上一條邊的人的顏色
    emit board_state_changed(game, edge, is_gained_box);
    // 3. add record
    game_record.push_back(game);
    edge_record.push_back(edge);
    // 4. 檢查遊戲結束
    if(game_logic::is_terminal(game)) {
      handle_game_over();
    } else {
      // 5. 觸發下一輪 AI 檢查
      check_ai_turn();
    }
  }
  void on_ai_move_finished(int edge) {
    // 1. 解除思考鎖定
    is_ai_thinking= false;
    // 2. 執行走步
    execute_move(edge);
  }
  // 移除最新下棋
  void undo_move() {
    // 初始棋局至少一個
    if(game_record.size() == 1) { return; }
    if(edge_record.size() == 0) { return; }
    emit move_undoed(edge_record.back());
    game_record.pop_back();
    edge_record.pop_back();
    game= game_record.back();
  }
  void load_game(const Game_state& other) {
    game= other;
    game_record.clear();
    game_record.push_back(game);
    edge_record.clear();
    emit game_loaded(game);
    emit log_message("Game loaded from file.");
  }
  void start_game() { check_ai_turn(); }
  // 注意：這裡假設你想要呼叫深度限制的搜尋，並取得全部子節點分數 (預設深度給 24)
  std::vector<int> get_all_move_values() {
    if(players[0] != nullptr) {
      return players[0]->get_search_result(game, 24, true).all_move_scores;
    }
    return std::vector<int>(NUM_EDGES, -1e9); // 若 P1 是人類，回傳空資料
  }
signals:
  // 棋盤信號
  void board_state_changed(const Game_state& game, int edge, bool is_gained_box);
  void move_undoed(int edge);
  void game_loaded(const Game_state& game);
  void game_reseted();
  // 需要顯示文字訊息 (通知 MessageBox 或 Status bar)
  void log_message(const QString& msg);
  // 遊戲結束 (通知 GameWidget 彈窗)
  void game_finished(QString winner_name, int score_diff);
  // 內部用：AI 算完了
  void ai_move_finished(int edge);
private:
  void update_player_name(int idx, const QString& type_name) {
    player_names[idx]= QString("P%1 %2").arg(idx + 1).arg(type_name);
  }
  void check_ai_turn() {
    if(game_logic::is_terminal(game)) return;
    int cp= game.current_player;
    // 如果當前玩家是 AI 且沒有在思考中
    if(players[cp] != nullptr && !is_ai_thinking) { run_ai_thread(cp); }
  }
  void run_ai_thread(int player_idx) {
    is_ai_thinking= true;
    // 必須用 Raw Pointer 傳入 Lambda，因為 unique_ptr 不能複製
    Ai_interface* ai_ptr= players[player_idx].get();
    Game_state state_copy= game;
    auto future= QtConcurrent::run([this, ai_ptr, state_copy]() {
      // --- AI 執行緒 ---
      // 使用新的 get_search_result 介面，假設預設搜索深度為 24
      ai_global::Search_result result= ai_ptr->get_search_result(state_copy, 24, false);
      emit ai_move_finished(result.best_move);
    });
  }
  void handle_game_over() {
    emit log_message("=== GAME OVER ===");
    // 計算總佔領格子數，用以推算雙方絕對分數
    int total_captured= 0;
    for(int i= 0; i < NUM_BOXES; ++i) {
      if((game.edges & game_logic::box_masks[i]) == game_logic::box_masks[i]) {
        total_captured++;
      }
    }
    int p1_score= (total_captured + game.relative_score) / 2;
    int p2_score= (total_captured - game.relative_score) / 2;
    QString winner;
    int winner_id= game_logic::get_winner(game);
    if(winner_id == 1) {
      winner= player_names[0];
    } else if(winner_id == 2) {
      winner= player_names[1];
    } else {
      winner= "Tie";
    }
    emit log_message(QString("Score: %1 - %2").arg(p1_score).arg(p2_score));
    emit game_finished(winner, std::abs(p1_score - p2_score));
  }
};
