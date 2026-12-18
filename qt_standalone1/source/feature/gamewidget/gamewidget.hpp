#pragma once
#include <QtGui/QResizeEvent>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>
#include <memory>
// Core
// 假設 PlayerConfig 也已被重構為 Player_config，若無請自行修改回 PlayerConfig
#include "../../core/config_struct.hpp"
#include "../../core/gamecontroller.hpp"
// AI
#include "../../ai/aifactory.hpp"
// Components
#include "../../component/board/boardwidget.hpp"
#include "../../component/messagebox.hpp"
class Game_widget: public QWidget {
  Q_OBJECT
public:
  Game_widget(Player_config p1_cfg, Player_config p2_cfg, QWidget* parent= nullptr)
      : QWidget(parent) {
    /* UI 佈局 */
    auto* main_layout= new QVBoxLayout(this);
    // 頂部選單列
    auto* top_bar= new QHBoxLayout();
    auto* exit_btn= new QPushButton("Exit to Menu");
    exit_btn->setCursor(Qt::PointingHandCursor);
    exit_btn->setMaximumWidth(150);
    top_bar->addWidget(exit_btn);
    // 將按鈕推到左邊
    top_bar->addStretch();
    main_layout->addLayout(top_bar);
    // 核心棋盤 Widget
    auto* game_area_layout= new QHBoxLayout();
    // 設定 Policy 讓它盡量伸展
    m_board= new Board_widget(this);
    m_board->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    game_area_layout->addWidget(m_board, 3); // 參數 3 是權重 (Stretch Factor)
    // 右邊：MessageBox (假設類別名已更新為 Message_box)
    // 這裡不需要給 parent，因為 addWidget 會自動重設 parent
    m_msg_box= new Message_box(nullptr, 100, "Game Logs");
    // 設定 MessageBox 不要縮得太小，給個固定寬度或最小寬度
    m_msg_box->setFixedWidth(300);
    game_area_layout->addWidget(m_msg_box, 0); // 權重 0，保持固定寬度
    // 將遊戲區域加入主佈局
    main_layout->addLayout(game_area_layout);
    // --- 2. 邏輯初始化 ---
    m_controller= new Game_controller(this);
    setup_player(0, p1_cfg);
    setup_player(1, p2_cfg);
    // --- 3. 信號連接 ---
    // UI -> Logic : Human clicked
    connect(m_board, &Board_widget::edge_clicked, m_controller,
        &Game_controller::on_user_edge_clicked);
    // Logic -> UI: Logic call update
    connect(m_controller, &Game_controller::board_state_changed, m_board,
        &Board_widget::update_game_state);
    // Logic -> UI: Msg Box
    // 假設 Message_box 依然有 append 這個 slot
    connect(m_controller, &Game_controller::log_message, m_msg_box, &Message_box::append);
    // Logic -> UI: Msg Game Ended
    connect(m_controller, &Game_controller::game_finished, this,
        [this](QString winner, int score_diff) {
          m_board->setEnabled(false); // 鎖定棋盤
          m_msg_box->append("---------------------");
          m_msg_box->append(QString("GAME OVER! Winner: %1").arg(winner));
          m_msg_box->append(QString("Score Difference: %1").arg(score_diff));
          // 確保 MessageBox 在最上層並可見
          m_msg_box->show();
          m_msg_box->raise();
        });
    // This -> This: Exit btn
    connect(exit_btn, &QPushButton::clicked, this, &Game_widget::exit_signal);
    /* Start */
    m_controller->start_game();
  }
  void setup_player(int idx, const Player_config& cfg) {
    // 假設 AIRegistry 和 AIFactory 的名稱未變動，且其介面仍維持小駝峰
    auto factory= AIRegistry::instance().getFactory(cfg.type);
    if(!factory) {
      m_controller->set_human_player(idx);
      return;
    }
    auto ai= factory->createAI(cfg.params);
    if(ai) {
      m_controller->set_ai_player(idx, std::move(ai));
    } else {
      m_controller->set_human_player(idx);
    }
  }
signals:
  void exit_signal();
private:
  Board_widget* m_board;
  Message_box* m_msg_box;
  Game_controller* m_controller;
};
