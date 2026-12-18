#pragma once
#include "aifactory.hpp"
#include <Monitor_stats.hpp>
#include <ai/Negamax_TT_subboard_Stuckboard_par.hpp>
#include <string>
/*
 */
class Human_factory: public AIFactory {
public:
  static constexpr const char* name= "Human";
  QString getName() const override { return QString::fromUtf8(name); }
  Ai_config_widget* createConfigWidget(QWidget* parent) const override {
    return new Human_config(parent);
  }
  std::unique_ptr<Ai_interface> createAI(const QVariantMap&) const override {
    return nullptr;
  }
};
/*
 */
class Negamax_par_factory: public AIFactory {
public:
  static constexpr const char* name= "Negamax TT Stuckboard Par";
  QString getName() const override { return QString::fromUtf8(name); }
  Ai_config_widget* createConfigWidget(QWidget* parent) const override {
    return new Negamax_par_config(parent);
  }
  std::unique_ptr<Ai_interface> createAI(const QVariantMap& params) const override {
    int depth= params.value("depth", 24).toInt();
    size_t tt_capacity= params.value("tt_capacity", 1 << 24).toULongLong();
    int threads= params.value("threads", 4).toInt();
    // 1. 先動態配置 AI 物件 (指標)
    auto ai_ptr= std::make_unique<Negamax_TT_subboard_Stuckboard_par<Monitor_stats>>(
        depth, tt_capacity, threads);
    // 2. 將該指標 Move 進 Ai_adapter 中
    return std::make_unique<
        Ai_adapter<Negamax_TT_subboard_Stuckboard_par<Monitor_stats>>>(
        std::move(ai_ptr), std::string(name));
  }
};
