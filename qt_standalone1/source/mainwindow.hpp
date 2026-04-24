#pragma once
#include "feature/gamewidget/gamesettingdialog.hpp"
#include "feature/gamewidget/gamewidget.hpp"
#include "feature/generatewidget/generatewidget.hpp"
//#include "feature/solverwidget/solversettingdialog.hpp"
#include "feature/solverwidget/solverwidget.hpp"
#include <QtGui/QAction>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QVBoxLayout>
/*
 */
class MainWindow: public QMainWindow {
  Q_OBJECT
public:
  /*
  */
  MainWindow() {
    // UI
    // 中央區域放 StackedWidget
    m_stack= new QStackedWidget();
    setCentralWidget(m_stack);
    initHomePage();
    // 頂部選單
    createMenuBar();
    resize(1000, 800);
    setWindowTitle("Dots and Boxes AI Tool");
  }
private:
  /* 初始化中央方框
   */
  void initHomePage() {
    m_homePage= new QWidget();
    auto* layout= new QVBoxLayout(m_homePage);
    auto* title= new QLabel("Dots & Boxes");
    title->setStyleSheet("font-size: 60px; color: #ccc; font-weight: bold;");
    title->setAlignment(Qt::AlignCenter);
    auto* subtitle= new QLabel("Press 'Game -> New Game' to start");
    subtitle->setStyleSheet("font-size: 20px; color: #888;");
    subtitle->setAlignment(Qt::AlignCenter);
    layout->addStretch();
    layout->addWidget(title);
    layout->addWidget(subtitle);
    layout->addStretch();
    m_stack->addWidget(m_homePage);
  }
  /* menuBar->addMenu 是第一層, xxxMenu->addAction 是第二層
   */
  void createMenuBar() {
    //
    QAction* newGameAct= new QAction("&New Game", this);
    newGameAct->setShortcut(QKeySequence::New); // Ctrl+N
    newGameAct->setStatusTip("Start a new game session");
    connect(newGameAct, &QAction::triggered, this, &MainWindow::openGameSettingDialog);
    //
    QAction* solverAct= new QAction("S&olver", this);
    connect(solverAct, &QAction::triggered, this, &MainWindow::startSolverWidget);
    //
    QAction* generateAct= new QAction("G&enerate", this);
    connect(generateAct, &QAction::triggered, this, &MainWindow::startGenerateWidget);
    //
    QAction* exitAct= new QAction("E&xit", this);
    exitAct->setShortcut(QKeySequence::Quit); // Ctrl+Q
    connect(exitAct, &QAction::triggered, this, &QWidget::close);
    //  MainWindow 內設
    QMenuBar* menuBar= this->menuBar();
    QMenu* gameMenu= menuBar->addMenu("&Game"); // &G 是快捷鍵 Alt+G
    gameMenu->addAction(newGameAct);
    gameMenu->addAction(solverAct);
    gameMenu->addAction(generateAct);
    gameMenu->addSeparator();
    gameMenu->addAction(exitAct);
    // TODO: Help 選單
    //QMenu* helpMenu= menuBar->addMenu("&Help");
    //helpMenu->addAction("About", [this]() {});
  }
private slots:
  void clearCurrentWidget() {
    if(m_currentWidget) {
      m_stack->removeWidget(m_currentWidget);
      m_currentWidget->deleteLater(); // QWidget 都有 deleteLater，所以這裡沒問題
      m_currentWidget= nullptr;
    }
  }
  void openGameSettingDialog() {
    GameSettingDialog dialog(this);
    // Dialog 中點擊同意
    if(dialog.exec() == QDialog::Accepted) {
      // 取得完整設定包
      PlayerConfig p1= dialog.getP1Config();
      PlayerConfig p2= dialog.getP2Config();
      startGameWidget(p1, p2);
    }
  }
  void startGameWidget(PlayerConfig p1, PlayerConfig p2) {
    // 如果已經有舊的遊戲在進行，先清理掉
    clearCurrentWidget();
    auto* gameWidget= new GameWidget(p1, p2);
    connect(gameWidget, &GameWidget::exitSignal, [this]() {
      // 收到銷毀信號，先回主頁面，然後銷毀 GameWidget
      m_stack->setCurrentWidget(m_homePage);
      clearCurrentWidget();
    });
    m_currentWidget= gameWidget;
    m_stack->addWidget(m_currentWidget);
    // 顯示
    m_stack->setCurrentWidget(m_currentWidget);
  }
  void startSolverWidget() {
    clearCurrentWidget();
    auto* solverWidget= new SolverWidget();
    connect(solverWidget, &SolverWidget::exitSignal, [this]() {
      m_stack->setCurrentWidget(m_homePage);
      clearCurrentWidget();
    });
    m_currentWidget= solverWidget;
    m_stack->addWidget(m_currentWidget);
    m_stack->setCurrentWidget(m_currentWidget);
  }
  void startGenerateWidget() {
    clearCurrentWidget();
    auto* generateWidget= new GenerateWidget();
    connect(generateWidget, &GenerateWidget::exitSignal, [this]() {
      m_stack->setCurrentWidget(m_homePage);
      clearCurrentWidget();
    });
    m_currentWidget= generateWidget;
    m_stack->addWidget(m_currentWidget);
    m_stack->setCurrentWidget(m_currentWidget);
  }
private:
  QStackedWidget* m_stack;
  QWidget* m_homePage; // 初始畫面，有個 Logo
  QWidget* m_currentWidget= nullptr;
};
