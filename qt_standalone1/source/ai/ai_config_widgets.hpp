#pragma once
#include <QtCore/QVariantMap>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QWidget>
// --- 基類：定義所有 AI 設定面板的介面 ---
class Ai_config_widget: public QWidget {
  Q_OBJECT
public:
  using QWidget::QWidget;
  // 取得與設定參數 (全面改用蛇形命名法)
  virtual QVariantMap get_params() const= 0;
  virtual void set_params(const QVariantMap& params)= 0;
  virtual ~Ai_config_widget()= default;
};
// --- Human (空白面板) ---
class Human_config: public Ai_config_widget {
public:
  Human_config(QWidget* parent= nullptr): Ai_config_widget(parent) {}
  void set_params(const QVariantMap&) override {}
  QVariantMap get_params() const override { return {}; } // 人類沒有參數
};
// --- Negamax_tt_stuckboard_par 的設定面板 ---
class Negamax_par_config: public Ai_config_widget {
public:
  Negamax_par_config(QWidget* parent= nullptr): Ai_config_widget(parent) {
    auto* layout= new QFormLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    // 1. 搜尋深度
    m_depth= new QSpinBox();
    m_depth->setRange(1, 100);
    m_depth->setValue(24); // 預設 24 層
    // 2. 置換表容量 (TT Capacity)
    m_tt_capacity= new QSpinBox();
    m_tt_capacity->setRange(1024, 1073741824); // 支援到約 10 億
    m_tt_capacity->setSingleStep(1048576);     // 每次調整 1M
    m_tt_capacity->setValue(16777216);         // 預設 1 << 24
    // 3. 執行緒數量
    m_threads= new QSpinBox();
    m_threads->setRange(1, 128);
    m_threads->setValue(4); // 預設 4 執行緒
    layout->addRow("Search Depth:", m_depth);
    layout->addRow("TT Capacity:", m_tt_capacity);
    layout->addRow("Threads:", m_threads);
  }
  void set_params(const QVariantMap& params) override {
    if(params.contains("depth")) { m_depth->setValue(params["depth"].toInt()); }
    if(params.contains("tt_capacity")) {
      m_tt_capacity->setValue(params["tt_capacity"].toInt());
    }
    if(params.contains("threads")) { m_threads->setValue(params["threads"].toInt()); }
  }
  QVariantMap get_params() const override {
    return { { "depth", m_depth->value() }, { "tt_capacity", m_tt_capacity->value() },
      { "threads", m_threads->value() } };
  }
private:
  QSpinBox* m_depth;
  QSpinBox* m_tt_capacity;
  QSpinBox* m_threads;
};
