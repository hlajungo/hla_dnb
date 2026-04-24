#pragma once
#include <QtCore/QVariantMap>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QWidget>
// --- 基類：定義所有 AI 設定面板的介面 ---
class AIConfigWidget: public QWidget {
  Q_OBJECT
public:
  using QWidget::QWidget;
  // 取得設定值
  virtual QVariantMap getParams() const= 0;
  virtual void setParams(const QVariantMap& params)= 0;
  virtual ~AIConfigWidget()= default;
};
// --- MCTS 的設定面板 ---
class BasicMCTSConfig: public AIConfigWidget {
public:
  BasicMCTSConfig(QWidget* parent= nullptr): AIConfigWidget(parent) {
    auto* layout= new QFormLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_runtime= new QSpinBox();
    m_runtime->setRange(100, 10000000); // ~166 mins at most
    m_runtime->setValue(4000);          // 預設值
    m_runtime->setSingleStep(100);
    m_c_param= new QDoubleSpinBox();
    m_c_param->setRange(0.1, 5.0);
    m_c_param->setValue(1.414);
    m_c_param->setSingleStep(0.1);
    layout->addRow("Run time (ms):", m_runtime);
    layout->addRow("Exploration (C):", m_c_param);
  }
  void setParams(const QVariantMap& params) override {
    if(params.contains("runtime")) { m_runtime->setValue(params["runtime"].toInt()); }
    if(params.contains("c_param")) { m_c_param->setValue(params["c_param"].toDouble()); }
  }
  QVariantMap getParams() const override {
    return { { "runtime", m_runtime->value() }, { "c_param", m_c_param->value() } };
  }
private:
  QSpinBox* m_runtime;
  QDoubleSpinBox* m_c_param;
};
// --- Negamax 的設定面板 ---
class BasicNegamaxConfig: public AIConfigWidget {
public:
  BasicNegamaxConfig(QWidget* parent= nullptr): AIConfigWidget(parent) {
    auto* layout= new QFormLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_depth= new QSpinBox();
    m_depth->setRange(1, 100000);
    m_depth->setValue(4);
    layout->addRow("Search Depth:", m_depth);
  }
  void setParams(const QVariantMap& params) override {
    if(params.contains("depth")) { m_depth->setValue(params["depth"].toInt()); }
  }
  QVariantMap getParams() const override { return { { "depth", m_depth->value() } }; }
private:
  QSpinBox* m_depth;
};
// --- Human (空白面板) ---
class HumanConfig: public AIConfigWidget {
public:
  HumanConfig(QWidget* parent= nullptr): AIConfigWidget(parent) {}
  void setParams(const QVariantMap&) override {}
  QVariantMap getParams() const override { return {}; } // 人類沒有參數
};
/*
 */
class NegamaxConfig: public AIConfigWidget {
public:
  NegamaxConfig(QWidget* parent= nullptr): AIConfigWidget(parent) {
    auto* layout= new QFormLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_depth= new QSpinBox();
    m_depth->setRange(1, 100000);
    m_depth->setValue(4);
    layout->addRow("Search Depth:", m_depth);
  }
  void setParams(const QVariantMap& params) override {
    if(params.contains("depth")) { m_depth->setValue(params["depth"].toInt()); }
  }
  QVariantMap getParams() const override { return { { "depth", m_depth->value() } }; }
private:
  QSpinBox* m_depth;
};
