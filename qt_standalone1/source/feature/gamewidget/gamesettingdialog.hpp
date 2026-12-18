#pragma once
#include "../../component/playersettingdialog.hpp"
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
/*
 */
class Game_setting_dialog: public QDialog {
  Q_OBJECT
private:
  Player_setting_section *m_p1Section, *m_p2Section;
public:
  explicit Game_setting_dialog(QWidget* parent= nullptr): QDialog(parent) {
    // UI
    setWindowTitle("New Game Setting");
    resize(400, 350);
    auto* layout= new QVBoxLayout(this);
    m_p1Section= new Player_setting_section("Player 1 (Red)");
    layout->addWidget(m_p1Section);
    m_p2Section= new Player_setting_section("Player 2 (Blue)");
    layout->addWidget(m_p2Section);
    auto* btnBox= new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    btnBox->button(QDialogButtonBox::Ok)->setText("Start Game");
    layout->addWidget(btnBox);
    // 信號傳遞父類
    connect(btnBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
  }
  Player_config get_p1_config() const { return m_p1Section->get_config(); }
  Player_config get_p2_config() const { return m_p2Section->get_config(); }
};
