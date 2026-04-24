#pragma once
#include "../../ai/aifactory.hpp"
#include "../../component/board/boardwidget.hpp"
#include "../../core/config_struct.hpp"
#include "../../core/gamecontroller.hpp"
#include "solversettingdialog.hpp"
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QGraphicsView>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>
#include <fstream>
#include <game.hpp>
/*
 */
class SolverWidget: public QWidget {
  Q_OBJECT
public:
  SolverWidget(QWidget* parent= nullptr): QWidget(parent) {
    /* Logic */
    m_controller= new GameController(this);
    /* UI */
    /* gameArea*/
    m_board= new BoardWidget(this);
    m_board->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* gameAreaLayout= new QHBoxLayout();
    gameAreaLayout->addWidget(m_board, 3); // 參數 3 是權重 (Stretch Factor)
    /* topBar*/
    auto* exitBtn= new QPushButton("Exit");
    exitBtn->setCursor(Qt::PointingHandCursor);
    exitBtn->setMaximumWidth(150);
    connect(exitBtn, &QPushButton::clicked, this, &SolverWidget::exitSignal);
    //
    auto* startBtn= new QPushButton("Start");
    startBtn->setMaximumWidth(150);
    connect(startBtn, &QPushButton::clicked, this, [this]() {
      if(cfg.mode == SolverMode::BestMove) {
        m_controller->startGame();
      } else if(cfg.mode == SolverMode::AllMoveValues) {
        std::vector<int> values= m_controller->get_all_move_values();
        for(int v: values) { std::cout << v << "\n"; }
      }
    });
    //
    auto* solverSettingBtn= new QPushButton("Setting");
    solverSettingBtn->setMaximumWidth(150);
    connect(solverSettingBtn, &QPushButton::clicked, this,
        &SolverWidget::openSolverSettingDialog);
    //
    auto* loadGameBtn= new QPushButton("Load Game");
    connect(loadGameBtn, &QPushButton::clicked, this, &SolverWidget::onLoadGame);
    connect(m_controller, &GameController::gameLoaded, m_board, &BoardWidget::loadBoard);
    auto* topBar= new QHBoxLayout();
    topBar->addWidget(solverSettingBtn);
    topBar->addWidget(startBtn);
    topBar->addWidget(loadGameBtn);
    topBar->addWidget(exitBtn);
    topBar->addStretch();
    auto* mainLayout= new QVBoxLayout(this);
    mainLayout->addLayout(topBar);
    mainLayout->addLayout(gameAreaLayout);
    /* Singal */
    connect(m_controller, &GameController::boardStateChanged, m_board,
        &BoardWidget::updateGameState);
    // Human Clicked
    connect(m_board, &BoardWidget::edgeClicked, m_controller,
        &GameController::onUserEdgeClicked);
  }
private slots:
  void openSolverSettingDialog() {
    SolverSettingDialog dialog(this);
    int empty_edge_num= static_cast<int>(NUM_EDGES - m_controller->game.edges.count());
    // 提前設定 Full depth
    PlayerConfig smartConfig;
    smartConfig.type= "Basic Negamax";
    smartConfig.params["depth"]= empty_edge_num;
    dialog.setSolverDefaultConfig(smartConfig);
    connect(&dialog, &SolverSettingDialog::aiTypeChanged, this,
        [&dialog, empty_edge_num](/*const QString& type*/) {
          // 打包當前的環境上下文 (使用 QVariantMap)
          QVariantMap context;
          context["depth"]= empty_edge_num;
          dialog.patchSolverParams(context);
        });
    // Dialog 中點擊同意
    if(dialog.exec() == QDialog::Accepted) {
      cfg= dialog.getSolverConfig();
      setupPlayer(0, cfg);
      setupPlayer(1, cfg);
    }
  }
  void onLoadGame() {
    // 1. 開啟檔案瀏覽器選取檔案
    QString fileName= QFileDialog::getOpenFileName(this,
        tr("Load Game"),                         // 標題
        "",                                      // 預設路徑
        tr("JSON Files (*.json);;All Files (*)") // 過濾器
    );
    if(fileName.isEmpty()) return; // 使用者按了取消
    // 2. 讀取與解析
    std::ifstream file(fileName.toStdString());
    if(!file.is_open()) {
      QMessageBox::critical(this, "Error", "Cannot open file!");
      return;
    }
    try {
      // 3. 解析 JSON
      json j;
      file >> j;
      // 4. 轉換為 Game_state
      Game_state loadedState;
      Game_logic::from_json(j, loadedState);
      // 5. 丟給 Controller 處理
      m_controller->loadGame(loadedState);
    } catch(const json::parse_error& e) {
      // JSON 格式錯誤 (例如括號不對稱)
      QMessageBox::critical(
          this, "Parse Error", QString("Invalid JSON format:\n%1").arg(e.what()));
    } catch(const std::exception& e) {
      // 其他邏輯錯誤
      QMessageBox::critical(
          this, "Error", QString("Failed to load game:\n%1").arg(e.what()));
    }
  }
signals:
  void exitSignal();
private:
  void setupPlayer(int idx, const SolverConfig& cfg) {
    auto factory= AIRegistry::instance().getFactory(cfg.aiConfig.type);
    if(!factory) {
      m_controller->set_human_player(idx);
      std::cout << "error: Factory failed.\n";
      return;
    }
    auto ai= factory->createAI(cfg.aiConfig.params);
    if(ai) {
      m_controller->set_ai_player(idx, std::move(ai));
    } else {
      m_controller->set_human_player(idx);
    }
    //size_t empty_edge_num = NUM_EDGES - m_controller->game.edges.count();
  }
private:
  SolverConfig cfg;
  BoardWidget* m_board;
  GameController* m_controller;
};
