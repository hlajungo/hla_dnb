#pragma once
#include "feature/gamewidget/gamesettingdialog.hpp"
#include "feature/gamewidget/gamewidget.hpp"
#include "feature/generatewidget/generatewidget.hpp"
#include "feature/solverwidget/solverwidget.hpp"
#include <QtGui/QAction>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QVBoxLayout>
class Main_window: public QMainWindow {
  Q_OBJECT
public:
  Main_window() {
    // UI
    // 中央區域放 StackedWidget
    m_stack= new QStackedWidget();
    setCentralWidget(m_stack);
    init_home_page();
    // 頂部選單
    create_menu_bar();
    resize(1000, 800);
    setWindowTitle("Dots and Boxes AI Tool");
  }
private:
  /* 初始化中央方框 */
  void init_home_page() {
    m_home_page= new QWidget();
    auto* layout= new QVBoxLayout(m_home_page);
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
    m_stack->addWidget(m_home_page);
  }
  /* menuBar->addMenu 是第一層, xxxMenu->addAction 是第二層 */
  void create_menu_bar() {
    QAction* new_game_act= new QAction("&New Game", this);
    new_game_act->setShortcut(QKeySequence::New); // Ctrl+N
    new_game_act->setStatusTip("Start a new game session");
    connect(
        new_game_act, &QAction::triggered, this, &Main_window::open_game_setting_dialog);
    QAction* solver_act= new QAction("S&olver", this);
    connect(solver_act, &QAction::triggered, this, &Main_window::start_solver_widget);
    QAction* generate_act= new QAction("G&enerate", this);
    connect(generate_act, &QAction::triggered, this, &Main_window::start_generate_widget);
    QAction* exit_act= new QAction("E&xit", this);
    exit_act->setShortcut(QKeySequence::Quit); // Ctrl+Q
    connect(exit_act, &QAction::triggered, this, &QWidget::close);
    // MainWindow 內設
    QMenuBar* menu_bar= this->menuBar();
    QMenu* game_menu= menu_bar->addMenu("&Game"); // &G 是快捷鍵 Alt+G
    game_menu->addAction(new_game_act);
    game_menu->addAction(solver_act);
    game_menu->addAction(generate_act);
    game_menu->addSeparator();
    game_menu->addAction(exit_act);
    // TODO: Help 選單
    //QMenu* help_menu = menu_bar->addMenu("&Help");
    //help_menu->addAction("About", [this]() {});
  }
private slots:
  void clear_current_widget() {
    if(m_current_widget) {
      m_stack->removeWidget(m_current_widget);
      m_current_widget->deleteLater(); // QWidget 都有 deleteLater，所以這裡沒問題
      m_current_widget= nullptr;
    }
  }
  void open_game_setting_dialog() {
    // 假設 Game_setting_dialog 已重構為 Game_setting_dialog
    Game_setting_dialog dialog(this);
    // Dialog 中點擊同意
    if(dialog.exec() == QDialog::Accepted) {
      // 取得完整設定包
      Player_config p1= dialog.get_p1_config();
      Player_config p2= dialog.get_p2_config();
      start_game_widget(p1, p2);
    }
  }
  void start_game_widget(Player_config p1, Player_config p2) {
    // 如果已經有舊的遊戲在進行，先清理掉
    clear_current_widget();
    auto* game_widget= new Game_widget(p1, p2);
    connect(game_widget, &Game_widget::exit_signal, [this]() {
      // 收到銷毀信號，先回主頁面，然後銷毀 Game_widget
      m_stack->setCurrentWidget(m_home_page);
      clear_current_widget();
    });
    m_current_widget= game_widget;
    m_stack->addWidget(m_current_widget);
    // 顯示
    m_stack->setCurrentWidget(m_current_widget);
  }
  void start_solver_widget() {
    clear_current_widget();
    auto* solver_widget= new Solver_widget();
    connect(solver_widget, &Solver_widget::exit_signal, [this]() {
      m_stack->setCurrentWidget(m_home_page);
      clear_current_widget();
    });
    m_current_widget= solver_widget;
    m_stack->addWidget(m_current_widget);
    m_stack->setCurrentWidget(m_current_widget);
  }
  void start_generate_widget() {
    clear_current_widget();
    auto* generate_widget= new Generate_widget();
    connect(generate_widget, &Generate_widget::exit_signal, [this]() {
      m_stack->setCurrentWidget(m_home_page);
      clear_current_widget();
    });
    m_current_widget= generate_widget;
    m_stack->addWidget(m_current_widget);
    m_stack->setCurrentWidget(m_current_widget);
  }
private:
  QStackedWidget* m_stack;
  QWidget* m_home_page; // 初始畫面，有個 Logo
  QWidget* m_current_widget= nullptr;
};
