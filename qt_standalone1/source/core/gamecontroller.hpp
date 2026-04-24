#pragma once
//#include <memory>
//#include <string>
//#include <vector>
//#include <iostream>
// Qt
#include <QtConcurrent/QtConcurrent>
#include <QtCore/QMetaObject>
#include <QtCore/QObject>
// dots and boxes
#include <ai/ai_adapter.hpp>
#include <game.hpp>
class GameController: public QObject {
  Q_OBJECT
public:
  // 遊戲核心數據
  Game_state game;
  std::vector<Game_state> game_record;
  std::vector<int> edge_record;
  // 玩家與 AI 管理
  std::unique_ptr<AI_Interface> players[2];
  QString player_names[2];
  bool is_ai_thinking= false;
public:
  // 建構函數不再依賴 GameScene，只依賴標準的 parent
  explicit GameController(QObject* parent= nullptr): QObject(parent) {
    player_names[0]= "P1 Human";
    player_names[1]= "P2 Human";
    // 內部信號連接：當 AI 思考完畢，觸發走步邏輯
    // 使用 QueuedConnection 確保從 AI 執行緒安全回到主執行緒
    //connect(this, &GameController::aiMoveFinished, this, &GameController::execute_move,
    //Qt::QueuedConnection);
    connect(this, &GameController::aiMoveFinished, this,
        &GameController::onAiMoveFinished, Qt::QueuedConnection);
    game_record.push_back(game);
  }
  // 設定 AI (Unique Ptr 版本 - 給 Factory 用)
  void set_ai_player(int player_idx, std::unique_ptr<AI_Interface> ai_object) {
    if(player_idx < 0 || player_idx > 1) return;
    QString aiName=
        QString::fromStdString(ai_object->get_name()); // 假設 interface 有 name()
    players[player_idx]= std::move(ai_object);
    updatePlayerName(player_idx, aiName);
  }
  // 設定人類
  void set_human_player(int player_idx) {
    if(player_idx < 0 || player_idx > 1) return;
    players[player_idx]= nullptr;
    updatePlayerName(player_idx, "Human");
  }
  // 獲取當前狀態 (給 Solver 用)
  Game_state getCurrentState() const { return game; }
public slots:
  // --- 輸入槽 (由外部 View 連接進來) ---
  // 當使用者點擊棋盤上的邊時呼叫此函數
  void onUserEdgeClicked(int edge) {
    if(is_ai_thinking || Game_logic::is_terminal(game)) { return; }
    // 如果當前是 AI 回合，忽略人類點擊
    if(players[game.current_player] != nullptr) { return; }
    execute_move(edge);
  }
  // 執行走步 (包含 AI 和人類)
  void execute_move(int edge) {
    bool is_gained_box;
    bool ret= Game_logic::try_make_move(game, edge, is_gained_box);
    if(!ret) return; // 無效移動
    // 1. 記錄是誰下的 (用於顯示訊息)
    int mover= is_gained_box ? game.current_player : !game.current_player;
    QString moveStr= QString::fromStdString(Game_logic::edge_to_move(edge).to_str());
    QString msg= QString("%1 played edge %2").arg(player_names[mover]).arg(moveStr);
    // 2. 發送信號通知 UI 更新
    emit logMessage(msg);
    // Game_state 沒紀錄下棋者, 不知道下上一條邊的人的顏色
    emit boardStateChanged(game, edge, is_gained_box);
    // 2. add record
    game_record.push_back(game);
    edge_record.push_back(edge);
    // 3. 檢查遊戲結束
    if(Game_logic::is_terminal(game)) {
      handle_game_over();
    } else {
      // 4. 觸發下一輪 AI 檢查
      check_ai_turn();
    }
  }
  void onAiMoveFinished(int edge) {
    // 1. 解除思考鎖定
    is_ai_thinking= false;
    // 2. 執行走步
    execute_move(edge);
  }
  // 移除最新下棋
  void undoMove() {
    // 初始棋局至少一個
    if(game_record.size() == 1) { return; }
    if(edge_record.size() == 0) { return; }
    emit moveUndoed(edge_record.back());
    game_record.pop_back();
    edge_record.pop_back();
    game= game_record.back();
  }
  //void resetGame() {
  //game= Game_state();
  //game_record.clear();
  //game_record.push_back(game);
  //emit gameReseted();
  //}
  void loadGame(const Game_state& other) {
    game= other;
    game_record.clear();
    game_record.push_back(game);
    edge_record.clear();
    emit gameLoaded(game);
    emit logMessage("Game loaded from file.");
  }
public slots:
  void startGame() { check_ai_turn(); }
  std::vector<int> get_all_move_values() { return players[0]->get_all_move_values(game); }
signals:
  // 棋盤信號
  void boardStateChanged(const Game_state& game, int edge, bool is_gained_box);
  void moveUndoed(int edge);
  void gameLoaded(const Game_state& game);
  void gameReseted();
  // 需要顯示文字訊息 (通知 MessageBox 或 Status bar)
  void logMessage(const QString& msg);
  // 遊戲結束 (通知 GameWidget 彈窗)
  void gameFinished(QString winnerName, int scoreDiff);
  // 內部用：AI 算完了
  void aiMoveFinished(int edge);
private:
  void updatePlayerName(int idx, const QString& typeName) {
    player_names[idx]= QString("P%1 %2").arg(idx + 1).arg(typeName);
  }
  void check_ai_turn() {
    if(Game_logic::is_terminal(game)) return;
    int cp= game.current_player;
    // 如果當前玩家是 AI 且沒有在思考中
    if(players[cp] != nullptr && !is_ai_thinking) { run_ai_thread(cp); }
  }
  void run_ai_thread(int player_idx) {
    is_ai_thinking= true;
    // 必須用 Raw Pointer 傳入 Lambda，因為 unique_ptr 不能複製
    AI_Interface* ai_ptr= players[player_idx].get();
    Game_state state_copy= game;
    auto future= QtConcurrent::run([this, ai_ptr, state_copy]() {
      // --- AI 執行緒 ---
      int best_edge= ai_ptr->get_best_move(state_copy);
      emit aiMoveFinished(best_edge);
    });
  }
  void handle_game_over() {
    emit logMessage("=== GAME OVER ===");
    int s0= game.scores[0];
    int s1= game.scores[1];
    QString winner;
    if(s0 > s1)
      winner= player_names[0];
    else if(s0 < s1)
      winner= player_names[1];
    else
      winner= "Tie";
    emit logMessage(QString("Score: %1 - %2").arg(s0).arg(s1));
    // 發送結構化的結束信號
    emit gameFinished(winner, std::abs(s0 - s1));
  }
};
