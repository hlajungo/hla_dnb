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
class Player_setting_section: public QWidget {
  Q_OBJECT
private:
  QComboBox* m_combo;
  QStackedWidget* m_stack;
signals:
  void ai_type_changed(const QString& type);
public:
  Player_setting_section(const QString& title, QWidget* parent= nullptr)
      : QWidget(parent) {
    auto* main_layout= new QVBoxLayout(this);
    auto* group= new QGroupBox(title);
    auto* layout= new QVBoxLayout(group);
    m_combo= new QComboBox();
    m_stack= new QStackedWidget();
    // 假設 AIRegistry 尚未徹底重構方法名稱，維持原介面呼叫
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
    main_layout->addWidget(group);
    // 當 combobox 切換，把索引給 m_stack 並切換到那頁
    // currentIndexChanged 信號有一個 QString 版本，明確指定用 int 版本
    connect(m_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
        [this](int index) {
          m_stack->setCurrentIndex(index);
          emit ai_type_changed(m_combo->itemText(index));
        });
    // 初始化：預設選第一個
    if(m_combo->count() > 0) m_combo->setCurrentIndex(0);
  }
  // 3. 新增 Patch 函數：安全地注入環境參數
  // 假設外部傳入的參數是 QVariantMap
  void patch_params(const QVariantMap& context_params) {
    // 假設 AIConfigWidget 也已被重構為 Ai_config_widget
    auto* widget= qobject_cast<Ai_config_widget*>(m_stack->currentWidget());
    if(!widget) return;
    QVariantMap current_params= widget->get_params();
    bool changed= false;
    // 走訪外部傳進來的環境參數 (例如 depth=17)
    for(auto it= context_params.constBegin(); it != context_params.constEnd(); ++it) {
      // 核心邏輯：如果這個 AI Config 剛好有這個 Key，才覆寫它
      if(current_params.contains(it.key())) {
        current_params[it.key()]= it.value();
        changed= true;
      }
    }
    // 如果有更新，寫回 Widget
    if(changed) { widget->set_params(current_params); }
  }
  void set_config(const Player_config& cfg) {
    // 1. 根據字串找到 ComboBox 對應的索引
    int index= m_combo->findText(cfg.type);
    if(index != -1) {
      // 2. 切換下拉選單 (這會自動觸發信號去切換 m_stack)
      m_combo->setCurrentIndex(index);
      // 3. 取得該索引對應的 Config Widget
      // 使用 m_stack->widget(index) 比 currentWidget() 更安全，確保拿到的是對應那一頁
      QWidget* raw_widget= m_stack->widget(index);
      auto* config_widget= qobject_cast<Ai_config_widget*>(raw_widget);
      // 4. 如果轉型成功，寫入參數
      if(config_widget) { config_widget->set_params(cfg.params); }
    }
  }
  Player_config get_config() const {
    Player_config cfg;
    cfg.type= m_combo->currentText();
    // 額外用 qobject_cast 轉型以存取特定的設定資料
    auto* widget= qobject_cast<Ai_config_widget*>(m_stack->currentWidget());
    if(widget) { cfg.params= widget->get_params(); }
    return cfg;
  }
};
