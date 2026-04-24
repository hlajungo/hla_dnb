#pragma once
#include <QtCore/QDebug>
#include <QtCore/QMap>
#include <QtCore/QString>
#include "ai_config_widgets.hpp"
#include <ai/ai_adapter.hpp>
#include <memory>
#include <vector>
//#include <game.hpp>
class AIFactory {
public:
  virtual ~AIFactory()= default;
  // 1. AI 的顯示名稱 (如 "Basic MCTS")
  virtual QString getName() const= 0;
  // 2. 創建該 AI 對應的設定面板 UI
  virtual AIConfigWidget* createConfigWidget(QWidget* parent= nullptr) const= 0;
  // 3. 創建實際的 AI 物件 (回傳 AI_Interface 指標)
  // 注意：如果回傳 nullptr，代表這是「人類玩家」
  virtual std::unique_ptr<AI_Interface> createAI(const QVariantMap& params) const= 0;
};
class AIRegistry {
public:
  static AIRegistry& instance() {
    static AIRegistry inst;
    return inst;
  }
  // 註冊一個工廠
  void registerFactory(std::shared_ptr<AIFactory> factory) {
    if(!factory) return;
    m_factories.insert(factory->getName(), factory);
    // 保持順序 (如果需要特定順序，可以用 vector 存 name)
    m_names.push_back(factory->getName());
  }
  // 方便的模板註冊函數
  template<typename T> void registerType() { registerFactory(std::make_shared<T>()); }
  // 根據名字獲取工廠
  std::shared_ptr<AIFactory> getFactory(const QString& name) const {
    return m_factories.value(name, nullptr);
  }
  // 獲取所有已註冊的 AI 名字
  const std::vector<QString>& getAvailableNames() const { return m_names; }
private:
  AIRegistry()= default;
  QMap<QString, std::shared_ptr<AIFactory>> m_factories;
  std::vector<QString> m_names;
};
