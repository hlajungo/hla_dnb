#pragma once
#include <QtGui/QResizeEvent>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>
#include <memory>
// Core
#include "../../core/config_struct.hpp"
#include "../../core/gamecontroller.hpp"
// AI
#include "../../ai/aifactory.hpp"
// Components
#include "../../component/board/boardwidget.hpp"
#include "../../component/messagebox.hpp"
class GameWidget: public QWidget {
  Q_OBJECT
public:
  GameWidget(PlayerConfig p1Cfg, PlayerConfig p2Cfg, QWidget* parent= nullptr)
      : QWidget(parent) {
    /* UI 佈局 */
    auto* mainLayout= new QVBoxLayout(this);
    // 頂部選單列
    auto* topBar= new QHBoxLayout();
    auto* exitBtn= new QPushButton("Exit to Menu");
    exitBtn->setCursor(Qt::PointingHandCursor);
    exitBtn->setMaximumWidth(150);
    topBar->addWidget(exitBtn);
    // 將按鈕推到左邊
    topBar->addStretch();
    mainLayout->addLayout(topBar);
    // 核心棋盤 Widget
    auto* gameAreaLayout= new QHBoxLayout();
    // 設定 Policy 讓它盡量伸展
    m_board= new BoardWidget(this);
    m_board->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    gameAreaLayout->addWidget(m_board, 3); // 參數 3 是權重 (Stretch Factor)
    // 右邊：MessageBox
    // 這裡不需要給 parent，因為 addWidget 會自動重設 parent
    m_msgBox= new MessageBox(nullptr, 100, "Game Logs");
    // 設定 MessageBox 不要縮得太小，給個固定寬度或最小寬度
    m_msgBox->setFixedWidth(300);
    gameAreaLayout->addWidget(m_msgBox, 0); // 權重 0，保持固定寬度
    // 將遊戲區域加入主佈局
    mainLayout->addLayout(gameAreaLayout);
    // --- 2. 邏輯初始化 ---
    m_controller= new GameController(this);
    setupPlayer(0, p1Cfg);
    setupPlayer(1, p2Cfg);
    // --- 3. 信號連接 ---
    // UI -> Logic : Human clicked
    connect(m_board, &BoardWidget::edgeClicked, m_controller,
        &GameController::onUserEdgeClicked);
    // Logic -> UI: Logic call update
    connect(m_controller, &GameController::boardStateChanged, m_board,
        &BoardWidget::updateGameState);
    // Logic -> UI: Msg Box
    connect(m_controller, &GameController::logMessage, m_msgBox, &MessageBox::append);
    // Logic -> UI: Msg Game Ended
    connect(m_controller, &GameController::gameFinished, this,
        [this](QString winner, int scoreDiff) {
          m_board->setEnabled(false); // 鎖定棋盤
          m_msgBox->append("---------------------");
          m_msgBox->append(QString("GAME OVER! Winner: %1").arg(winner));
          m_msgBox->append(QString("Score Difference: %1").arg(scoreDiff));
          // 確保 MessageBox 在最上層並可見
          m_msgBox->show();
          m_msgBox->raise();
        });
    // This -> This: Exit btn
    connect(exitBtn, &QPushButton::clicked, this, &GameWidget::exitSignal);
    /* Start */
    m_controller->startGame();
  }
  void setupPlayer(int idx, const PlayerConfig& cfg) {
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
  void exitSignal();
private:
  BoardWidget* m_board;
  MessageBox* m_msgBox;
  GameController* m_controller;
};
