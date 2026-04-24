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
#include <fstream>
/*
 */
class GenerateWidget: public QWidget {
  Q_OBJECT
public:
  GenerateWidget(QWidget* parent= nullptr): QWidget(parent) {
    /* Logic */
    m_controller= new GameController(this);
    m_controller->set_human_player(0);
    m_controller->set_human_player(1);
    /* gameArea*/
    m_board= new BoardWidget(this);
    m_board->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* gameAreaLayout= new QHBoxLayout();
    gameAreaLayout->addWidget(m_board, 3); // 參數 3 是權重 (Stretch Factor)
    /* UI */
    /* topBar*/
    auto* exitBtn= new QPushButton("Exit");
    exitBtn->setCursor(Qt::PointingHandCursor);
    exitBtn->setMaximumWidth(150);
    connect(exitBtn, &QPushButton::clicked, this, &GenerateWidget::exitSignal);
    //
    auto* saveBtn= new QPushButton("Save");
    saveBtn->setMaximumWidth(150);
    connect(saveBtn, &QPushButton::clicked, this, &GenerateWidget::onSave);
    // TODO: Make a reset button
    //auto* resetBtn= new QPushButton("Reset");
    //resetBtn->setMaximumWidth(150);
    //connect(resetBtn, &QPushButton::clicked, m_board, &BoardWidget::resetBoard);
    //
    auto* undoBtn= new QPushButton("Undo");
    undoBtn->setMaximumWidth(150);
    connect(undoBtn, &QPushButton::clicked, m_controller, &GameController::undoMove);
    connect(m_controller, &GameController::moveUndoed, m_board, &BoardWidget::undoState);
    // Ctrl+Z
    auto* undoShortcut= new QShortcut(QKeySequence::Undo, this);
    connect(undoShortcut, &QShortcut::activated, m_controller, &GameController::undoMove);
    //
    auto* topBar= new QHBoxLayout();
    topBar->addWidget(exitBtn);
    topBar->addWidget(saveBtn);
    //topBar->addWidget(resetBtn);
    topBar->addWidget(undoBtn);
    topBar->addStretch();
    /* mainLayout */
    auto* mainLayout= new QVBoxLayout(this);
    mainLayout->addLayout(topBar);
    mainLayout->addLayout(gameAreaLayout);
    /* Singal */
    connect(m_controller, &GameController::boardStateChanged, m_board,
        &BoardWidget::updateGameState);
    connect(m_board, &BoardWidget::edgeClicked, m_controller,
        &GameController::onUserEdgeClicked);
  }
private slots:
  // 開啟文件瀏覽器，把當前局面變成 json 並儲存到瀏覽器的指定文件
  void onSave() {
    // 1. 開啟檔案對話框，過濾 .json 檔案
    QString fileName= QFileDialog::getSaveFileName(this,
        tr("Save Board State"), // 標題
        "",                     // 預設路徑 (空字串代表當前目錄)
        tr("JSON Files (*.json);;All Files (*)") // 過濾器
    );
    // 如果使用者按取消，fileName 會是空的
    if(fileName.isEmpty()) return;
    // 2. 確保副檔名
    if(!fileName.endsWith(".json", Qt::CaseInsensitive)) { fileName+= ".json"; }
    // 3. 序列化當前遊戲狀態
    json j;
    Game_logic::to_json(m_controller->game, j);
    // 4. 寫入檔案
    std::ofstream file(fileName.toStdString());
    if(file.is_open()) {
      file << j.dump(4); // dump(4) 用於美化縮排
      file.close();
      //QMessageBox::information(this, "Success", "Board saved successfully!");
    } else {
      QMessageBox::critical(this, "Error", "Could not save file!");
    }
  }
signals:
  void exitSignal();
private:
  PlayerConfig cfg;
  BoardWidget* m_board;
  GameController* m_controller;
};
