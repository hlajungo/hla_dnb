#pragma once
#include "../../component/board/boardwidget.hpp"
#include "../../core/config_struct.hpp"
#include "../../core/gamecontroller.hpp"
#include <QtGui/QKeySequence>    // 按鍵序列
#include <QtGui/QShortcut>       // 快捷鍵
#include <QtWidgets/QFileDialog> // 檔案瀏覽器
#include <QtWidgets/QGraphicsView>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QMessageBox> // 提示框
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>
#include <State_io.hpp>
#include <fstream>
class Generate_widget: public QWidget {
  Q_OBJECT
public:
  Generate_widget(QWidget* parent= nullptr): QWidget(parent) {
    /* Logic */
    m_controller= new Game_controller(this);
    m_controller->set_human_player(0);
    m_controller->set_human_player(1);
    /* game_area */
    m_board= new Board_widget(this);
    m_board->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* game_area_layout= new QHBoxLayout();
    game_area_layout->addWidget(m_board, 3); // 參數 3 是權重 (Stretch Factor)
    /* UI */
    /* top_bar */
    auto* exit_btn= new QPushButton("Exit");
    exit_btn->setCursor(Qt::PointingHandCursor);
    exit_btn->setMaximumWidth(150);
    connect(exit_btn, &QPushButton::clicked, this, &Generate_widget::exit_signal);
    auto* save_btn= new QPushButton("Save");
    save_btn->setMaximumWidth(150);
    connect(save_btn, &QPushButton::clicked, this, &Generate_widget::on_save);
    // TODO: Make a reset button
    //auto* reset_btn = new QPushButton("Reset");
    //reset_btn->setMaximumWidth(150);
    //connect(reset_btn, &QPushButton::clicked, m_board, &Board_widget::reset_board);
    auto* undo_btn= new QPushButton("Undo");
    undo_btn->setMaximumWidth(150);
    connect(undo_btn, &QPushButton::clicked, m_controller, &Game_controller::undo_move);
    connect(
        m_controller, &Game_controller::move_undoed, m_board, &Board_widget::undo_state);
    // Ctrl+Z
    auto* undo_shortcut= new QShortcut(QKeySequence::Undo, this);
    connect(
        undo_shortcut, &QShortcut::activated, m_controller, &Game_controller::undo_move);
    auto* top_bar= new QHBoxLayout();
    top_bar->addWidget(exit_btn);
    top_bar->addWidget(save_btn);
    //top_bar->addWidget(reset_btn);
    top_bar->addWidget(undo_btn);
    top_bar->addStretch();
    /* main_layout */
    auto* main_layout= new QVBoxLayout(this);
    main_layout->addLayout(top_bar);
    main_layout->addLayout(game_area_layout);
    /* Signal */
    connect(m_controller, &Game_controller::board_state_changed, m_board,
        &Board_widget::update_game_state);
    connect(m_board, &Board_widget::edge_clicked, m_controller,
        &Game_controller::on_user_edge_clicked);
  }
private slots:
  // 開啟文件瀏覽器，把當前局面變成 json 並儲存到瀏覽器的指定文件
  void on_save() {
    // 1. 開啟檔案對話框，過濾 .json 檔案
    QString file_name= QFileDialog::getSaveFileName(this,
        tr("Save Board State"), // 標題
        "",                     // 預設路徑 (空字串代表當前目錄)
        tr("JSON Files (*.json);;All Files (*)") // 過濾器
    );
    // 如果使用者按取消，file_name 會是空的
    if(file_name.isEmpty()) return;
    // 2. 確保副檔名
    if(!file_name.endsWith(".json", Qt::CaseInsensitive)) { file_name+= ".json"; }
    // 3. 序列化當前遊戲狀態
    json j;
    State_io::save_state(m_controller->game, j);
    // 4. 寫入檔案
    std::ofstream file(file_name.toStdString());
    if(file.is_open()) {
      file << j.dump(4); // dump(4) 用於美化縮排
      file.close();
      //QMessageBox::information(this, "Success", "Board saved successfully!");
    } else {
      QMessageBox::critical(this, "Error", "Could not save file!");
    }
  }
signals:
  void exit_signal();
private:
  Player_config cfg;
  Board_widget* m_board;
  Game_controller* m_controller;
};
