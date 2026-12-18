#pragma once
// 假設之前的檔案已經重構為對應名稱
#include "../../component/playersettingdialog.hpp"
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
enum class Solver_mode {
  best_move,      // 只找一步 (快)
  all_move_values // 分析全盤 (慢，但有熱圖)
};
struct Solver_config {
  Player_config ai_config;
  Solver_mode mode;
};
class Solver_setting_dialog: public QDialog {
  Q_OBJECT
signals:
  void ai_type_changed(const QString& type);
public:
  explicit Solver_setting_dialog(QWidget* parent= nullptr): QDialog(parent) {
    setWindowTitle("New Solver Setting");
    resize(400, 350);
    // 1. Mode
    auto* mode_group= new QGroupBox("Analysis Mode");
    m_mode_combo= new QComboBox();
    // [關鍵技巧] addItem("顯示文字", 實際值)
    m_mode_combo->addItem(
        "Get Best Move (Fast)", QVariant::fromValue(Solver_mode::best_move));
    m_mode_combo->addItem("Get All Move Values (Heatmap)",
        QVariant::fromValue(Solver_mode::all_move_values));
    auto* mode_layout= new QVBoxLayout(mode_group);
    mode_layout->addWidget(m_mode_combo);
    // 2. Solver Section
    m_solver_section= new Player_setting_section("Solver Algorithm");
    // 3. btn
    auto* btn_box= new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    btn_box->button(QDialogButtonBox::Ok)->setText("Start Solve");
    connect(btn_box, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btn_box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto* layout= new QVBoxLayout(this);
    layout->addWidget(mode_group);
    layout->addWidget(m_solver_section);
    layout->addWidget(btn_box);
    // 轉發信號
    connect(m_solver_section, &Player_setting_section::ai_type_changed, this,
        &Solver_setting_dialog::ai_type_changed);
  }
  void patch_solver_params(const QVariantMap& context_params) {
    m_solver_section->patch_params(context_params);
  }
  // 允許外部設定預設值
  void set_solver_default_config(const Player_config& cfg) {
    if(m_solver_section) {
      m_solver_section->set_config(cfg); // 呼叫上一輪我們實作的 set_config
    }
  }
  Solver_config get_solver_config() const {
    Solver_config cfg;
    // 1. 獲取 AI 設定
    cfg.ai_config= m_solver_section->get_config();
    // 2. 獲取模式 (從 UserData 轉回來)
    cfg.mode= m_mode_combo->currentData().value<Solver_mode>();
    return cfg;
  }
private:
  Player_setting_section* m_solver_section;
  QComboBox* m_mode_combo;
};
