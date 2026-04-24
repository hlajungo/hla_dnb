#pragma once
#include "aifactory.hpp"
/*
 */
class HumanFactory: public AIFactory {
public:
  static constexpr std::string name= "Human";
  QString getName() const override { return QString::fromUtf8(name); }
  AIConfigWidget* createConfigWidget(QWidget* parent) const override {
    return new HumanConfig(parent);
  }
  std::unique_ptr<AI_Interface> createAI(const QVariantMap&) const override {
    return nullptr;
  }
};
/*
 */
class BasicMCTSFactory: public AIFactory {
public:
  static constexpr std::string name= "Basic MCTS";
  QString getName() const override { return QString::fromUtf8(name); }
  AIConfigWidget* createConfigWidget(QWidget* parent) const override {
    return new BasicMCTSConfig(parent);
  }
  std::unique_ptr<AI_Interface> createAI(const QVariantMap& params) const override {
    int runtime= params.value("runtime", 4000).toInt();
    return std::make_unique<AI_Adapter<Basic_MCTS>>(Basic_MCTS(runtime), name);
  }
};
/*
 */
class BasicNegamaxFactory: public AIFactory {
public:
  static constexpr std::string name= "Basic Negamax";
  QString getName() const override { return QString::fromUtf8(name); }
  AIConfigWidget* createConfigWidget(QWidget* parent) const override {
    return new BasicNegamaxConfig(parent);
  }
  std::unique_ptr<AI_Interface> createAI(const QVariantMap& params) const override {
    int depth= params.value("depth", 4).toInt();
    return std::make_unique<AI_Adapter<Basic_negamax<Monitor_stats>>>(
        Basic_negamax<Monitor_stats>(depth), name);
  }
};
class NegamaxFactory: public AIFactory {
public:
  static constexpr std::string name= "Negamax";
  QString getName() const override { return QString::fromUtf8(name); }
  AIConfigWidget* createConfigWidget(QWidget* parent) const override {
    return new NegamaxConfig(parent);
  }
  std::unique_ptr<AI_Interface> createAI(const QVariantMap& params) const override {
    int depth= params.value("depth", 4).toInt();
    return std::make_unique<AI_Adapter<Negamax<Monitor_stats>>>(
        Negamax<Monitor_stats>(depth), name);
  }
};
