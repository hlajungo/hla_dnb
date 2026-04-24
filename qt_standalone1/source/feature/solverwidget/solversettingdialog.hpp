#pragma once
#include "../../component/playersettingdialog.hpp"
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
enum class SolverMode {
  BestMove,     // 只找一步 (快)
  AllMoveValues // 分析全盤 (慢，但有熱圖)
};
struct SolverConfig {
  PlayerConfig aiConfig;
  SolverMode mode;
};
class SolverSettingDialog: public QDialog {
  Q_OBJECT
signals:
  void aiTypeChanged(const QString& type);
public:
  explicit SolverSettingDialog(QWidget* parent= nullptr): QDialog(parent) {
    setWindowTitle("New Solver Setting");
    resize(400, 350);
    // 1. Mode
    auto* modeGroup= new QGroupBox("Analysis Mode");
    m_modeCombo= new QComboBox();
    // [關鍵技巧] addItem("顯示文字", 實際值)
    m_modeCombo->addItem(
        "Get Best Move (Fast)", QVariant::fromValue(SolverMode::BestMove));
    m_modeCombo->addItem(
        "Get All Move Values (Heatmap)", QVariant::fromValue(SolverMode::AllMoveValues));
    auto* modeLayout= new QVBoxLayout(modeGroup);
    modeLayout->addWidget(m_modeCombo);
    // 2. Solver Section
    m_solverSection= new PlayerSettingSection("Solver Algorithm");
    // 3. btn
    auto* btnBox= new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    btnBox->button(QDialogButtonBox::Ok)->setText("Start Solve");
    connect(btnBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    //
    auto* layout= new QVBoxLayout(this);
    layout->addWidget(modeGroup);
    layout->addWidget(m_solverSection);
    layout->addWidget(btnBox);
    // 轉發信號
    connect(m_solverSection, &PlayerSettingSection::aiTypeChanged, this,
        &SolverSettingDialog::aiTypeChanged);
  }
  void patchSolverParams(const QVariantMap& contextParams) {
    m_solverSection->patchParams(contextParams);
  }
  // 允許外部設定預設值
  void setSolverDefaultConfig(const PlayerConfig& cfg) {
    if(m_solverSection) {
      m_solverSection->setConfig(cfg); // 呼叫上一輪我們實作的 setConfig
    }
  }
  SolverConfig getSolverConfig() const {
    SolverConfig cfg;
    // 1. 獲取 AI 設定
    cfg.aiConfig= m_solverSection->getConfig();
    // 2. 獲取模式 (從 UserData 轉回來)
    cfg.mode= m_modeCombo->currentData().value<SolverMode>();
    return cfg;
  }
private:
  PlayerSettingSection* m_solverSection;
  QComboBox* m_modeCombo;
};
//class SolverSettingDialog: public QDialog {
//Q_OBJECT
//public:
//explicit SolverSettingDialog(QWidget* parent= nullptr): QDialog(parent) {
//setWindowTitle("New Solver Setting");
//resize(400, 350);
//auto* layout= new QVBoxLayout(this);
//m_solverSection= new PlayerSettingSection("Solver");
//layout->addWidget(m_solverSection);
//auto* btnBox= new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
//btnBox->button(QDialogButtonBox::Ok)->setText("Continue");
//layout->addWidget(btnBox);
//connect(btnBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
//connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
//}
//PlayerConfig getSolverConfig() const { return m_solverSection->getConfig(); }
//private:
//PlayerSettingSection* m_solverSection;
//};
