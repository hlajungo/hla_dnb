#pragma once
#include "../ai/aifactory.hpp"
#include "../core/config_struct.hpp"
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QVBoxLayout>
/* 單個玩家選單 UI
 */
class PlayerSettingSection: public QWidget {
  Q_OBJECT
private:
  QComboBox* m_combo;
  QStackedWidget* m_stack;
signals:
  void aiTypeChanged(const QString& type);
public:
  PlayerSettingSection(const QString& title, QWidget* parent= nullptr): QWidget(parent) {
    auto* mainLayout= new QVBoxLayout(this);
    auto* group= new QGroupBox(title);
    auto* layout= new QVBoxLayout(group);
    m_combo= new QComboBox();
    m_stack= new QStackedWidget();
    const auto& names= AIRegistry::instance().getAvailableNames();
    for(const auto& name: names) {
      auto factory= AIRegistry::instance().getFactory(name);
      if(factory) {
        // 名字加到下拉選單
        m_combo->addItem(name);
        // 2. 創建 Config Widget 到 Stack
        m_stack->addWidget(factory->createConfigWidget(this));
      }
    }
    layout->addWidget(m_combo);
    layout->addWidget(m_stack);
    mainLayout->addWidget(group);
    // 當 combobox 切換，把索引給 m_stack 並切換到那頁
    // currentIndexChanged 信號有一個 QString 版本，明確指定用 int 版本
    connect(m_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
        [this](int index) {
          m_stack->setCurrentIndex(index);
          emit aiTypeChanged(m_combo->itemText(index));
        });
    // 初始化：預設選第一個
    if(m_combo->count() > 0) m_combo->setCurrentIndex(0);
  }
  // 3. 新增 Patch 函數：安全地注入環境參數
  // 假設你的 cfg.params 是 nlohmann::json (或 std::map)
  void patchParams(const QVariantMap& contextParams) {
    auto* widget= qobject_cast<AIConfigWidget*>(m_stack->currentWidget());
    if(!widget) return;
    QVariantMap currentParams= widget->getParams();
    bool changed= false;
    // 走訪外部傳進來的環境參數 (例如 depth=17)
    for(auto it= contextParams.constBegin(); it != contextParams.constEnd(); ++it) {
      // 核心邏輯：如果這個 AI Config 剛好有這個 Key，才覆寫它
      if(currentParams.contains(it.key())) {
        currentParams[it.key()]= it.value();
        changed= true;
      }
    }
    // 如果有更新，寫回 Widget
    if(changed) { widget->setParams(currentParams); }
  }
  void setConfig(const PlayerConfig& cfg) {
    // 1. 根據字串 (如 "MCTS") 找到 ComboBox 對應的索引
    int index= m_combo->findText(cfg.type);
    if(index != -1) {
      // 2. 切換下拉選單 (這會自動觸發信號去切換 m_stack)
      m_combo->setCurrentIndex(index);
      // 3. 取得該索引對應的 Config Widget
      // 使用 m_stack->widget(index) 比 currentWidget() 更安全，確保拿到的是對應那一頁
      QWidget* rawWidget= m_stack->widget(index);
      auto* configWidget= qobject_cast<AIConfigWidget*>(rawWidget);
      // 4. 如果轉型成功，寫入參數 (如 runtime=5000)
      if(configWidget) { configWidget->setParams(cfg.params); }
    } else {
      // 找不到該類型 (可能存檔裡的 AI 被刪除了)，保持預設或切回 Human
      // m_combo->setCurrentIndex(0);
    }
  }
  PlayerConfig getConfig() const {
    PlayerConfig cfg;
    cfg.type= m_combo->currentText();
    // m_stack->currentWidget() 是一個 QWidget*
    // 但不能直接存取到 AIConfigWidget 裡面的 getParams，額外用 qobject_case 換
    auto* widget= qobject_cast<AIConfigWidget*>(m_stack->currentWidget());
    if(widget) { cfg.params= widget->getParams(); }
    return cfg;
  }
};
