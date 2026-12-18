#pragma once
#include "../../ai/aifactory.hpp"
#include "../../component/board/boardwidget.hpp"
#include "../../core/config_struct.hpp"
#include "../../core/gamecontroller.hpp"
#include "solversettingdialog.hpp"
#include <Game_state.hpp>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QGraphicsView>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>
#include <State_io.hpp>
#include <fstream>
#include <iostream>
class Solver_widget: public QWidget {
  Q_OBJECT
public:
  Solver_widget(QWidget* parent= nullptr): QWidget(parent) {
    /* Logic */
    m_controller= new Game_controller(this);
    /* UI */
    /* game_area */
    m_board= new Board_widget(this);
    m_board->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* game_area_layout= new QHBoxLayout();
    game_area_layout->addWidget(m_board, 3); // 參數 3 是權重 (Stretch Factor)
    /* top_bar */
    auto* exit_btn= new QPushButton("Exit");
    exit_btn->setCursor(Qt::PointingHandCursor);
    exit_btn->setMaximumWidth(150);
    connect(exit_btn, &QPushButton::clicked, this, &Solver_widget::exit_signal);
    auto* start_btn= new QPushButton("Start");
    start_btn->setMaximumWidth(150);
    connect(start_btn, &QPushButton::clicked, this, [this]() {
      if(cfg.mode == Solver_mode::best_move) {
        m_controller->start_game();
      } else if(cfg.mode == Solver_mode::all_move_values) {
        std::vector<int> values= m_controller->get_all_move_values();
        for(int v: values) { std::cout << v << "\n"; }
      }
    });
    auto* solver_setting_btn= new QPushButton("Setting");
    solver_setting_btn->setMaximumWidth(150);
    connect(solver_setting_btn, &QPushButton::clicked, this,
        &Solver_widget::open_solver_setting_dialog);
    auto* load_game_btn= new QPushButton("Load Game");
    connect(load_game_btn, &QPushButton::clicked, this, &Solver_widget::on_load_game);
    connect(
        m_controller, &Game_controller::game_loaded, m_board, &Board_widget::load_board);
    auto* top_bar= new QHBoxLayout();
    top_bar->addWidget(solver_setting_btn);
    top_bar->addWidget(start_btn);
    top_bar->addWidget(load_game_btn);
    top_bar->addWidget(exit_btn);
    top_bar->addStretch();
    auto* main_layout= new QVBoxLayout(this);
    main_layout->addLayout(top_bar);
    main_layout->addLayout(game_area_layout);
    /* Signal */
    connect(m_controller, &Game_controller::board_state_changed, m_board,
        &Board_widget::update_game_state);
    // Human Clicked
    connect(m_board, &Board_widget::edge_clicked, m_controller,
        &Game_controller::on_user_edge_clicked);
  }
private slots:
  void open_solver_setting_dialog() {
    Solver_setting_dialog dialog(this);
    // 使用新版 game_logic 取得剩餘邊數
    int empty_edge_num= game_logic::get_empty_edge_num(m_controller->game.edges);
    // 提前設定 Full depth，使用剛才保留的 Negamax_tt_stuckboard_par
    Player_config smart_config;
    smart_config.type= "Negamax TT Stuckboard Par";
    smart_config.params["depth"]= empty_edge_num;
    dialog.set_solver_default_config(smart_config);
    connect(&dialog, &Solver_setting_dialog::ai_type_changed, this,
        [&dialog, empty_edge_num]() {
          // 打包當前的環境上下文 (使用 QVariantMap)
          QVariantMap context;
          context["depth"]= empty_edge_num;
          dialog.patch_solver_params(context);
        });
    // Dialog 中點擊同意
    if(dialog.exec() == QDialog::Accepted) {
      cfg= dialog.get_solver_config();
      setup_player(0, cfg);
      setup_player(1, cfg);
    }
  }
  void on_load_game() {
    // 1. 開啟檔案瀏覽器選取檔案
    QString file_name= QFileDialog::getOpenFileName(this,
        tr("Load Game"),                         // 標題
        "",                                      // 預設路徑
        tr("JSON Files (*.json);;All Files (*)") // 過濾器
    );
    if(file_name.isEmpty()) return; // 使用者按了取消
    // 2. 讀取與解析
    std::ifstream file(file_name.toStdString());
    if(!file.is_open()) {
      QMessageBox::critical(this, "Error", "Cannot open file!");
      return;
    }
    try {
      // 3. 解析 JSON
      json j;
      file >> j;
      // 4. 轉換為 Game_state (使用更新的命名空間 game_logic)
      Game_state loaded_state;
      State_io::load_state(loaded_state, j);
      // 5. 丟給 Controller 處理
      m_controller->load_game(loaded_state);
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
  void exit_signal();
private:
  void setup_player(int idx, const Solver_config& solver_cfg) {
    auto factory= AIRegistry::instance().getFactory(solver_cfg.ai_config.type);
    if(!factory) {
      m_controller->set_human_player(idx);
      std::cout << "error: Factory failed.\n";
      return;
    }
    auto ai= factory->createAI(solver_cfg.ai_config.params);
    if(ai) {
      m_controller->set_ai_player(idx, std::move(ai));
    } else {
      m_controller->set_human_player(idx);
    }
  }
private:
  Solver_config cfg;
  Board_widget* m_board;
  Game_controller* m_controller;
};
