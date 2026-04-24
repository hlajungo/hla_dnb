#pragma once
#include "../../component/playersettingdialog.hpp"
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
/*
 */
class GameSettingDialog: public QDialog {
  Q_OBJECT
private:
  PlayerSettingSection *m_p1Section, *m_p2Section;
public:
  explicit GameSettingDialog(QWidget* parent= nullptr): QDialog(parent) {
    // UI
    setWindowTitle("New Game Setting");
    resize(400, 350);
    auto* layout= new QVBoxLayout(this);
    m_p1Section= new PlayerSettingSection("Player 1 (Red)");
    layout->addWidget(m_p1Section);
    m_p2Section= new PlayerSettingSection("Player 2 (Blue)");
    layout->addWidget(m_p2Section);
    auto* btnBox= new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    btnBox->button(QDialogButtonBox::Ok)->setText("Start Game");
    layout->addWidget(btnBox);
    // 信號傳遞父類
    connect(btnBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
  }
  PlayerConfig getP1Config() const { return m_p1Section->getConfig(); }
  PlayerConfig getP2Config() const { return m_p2Section->getConfig(); }
};
