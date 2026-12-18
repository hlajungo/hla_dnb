#pragma once
#include "hla_dnb/ai/ai_global.hpp"
#include "hla_dnb/ai/iterative_deepening.hpp"
#include "hla_dnb/ai/negamax_tt.hpp"
#include "hla_dnb/ai/negamax_tt_sd2.hpp"
#include "hla_dnb/ai/random.hpp"
#include "hla_dnb/monitor/dummy_stats.hpp"
#include <algorithm>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#ifndef HLA_DNB_LUDII_AI_CLASS
#define HLA_DNB_LUDII_AI_CLASS Negamax_tt_sd2
#endif
#ifndef HLA_DNB_LUDII_AI_NAME
#define HLA_DNB_LUDII_AI_NAME "Negamax_tt_sd2"
#endif
#ifndef HLA_DNB_LUDII_TT_SIZE
#define HLA_DNB_LUDII_TT_SIZE (1 << 24)
#endif

namespace hla_dnb::ludii {

class Ludii_ai_engine {
public:
  virtual ~Ludii_ai_engine()= default;
  virtual ai::Search_result search(const core::Position& state, int depth_limit,
      int time_limit_ms= 0, int* completed_depth= nullptr)= 0;
  virtual std::string name() const= 0;
};

template<typename EngineT>
class Ludii_ai_wrapper final: public Ludii_ai_engine {
private:
  std::unique_ptr<EngineT> engine_;
  std::string name_;

public:
  explicit Ludii_ai_wrapper(std::string name)
      : engine_(std::make_unique<EngineT>()), name_(std::move(name)) {}

  ai::Search_result search(const core::Position& state, int depth_limit,
      int time_limit_ms= 0, int* completed_depth= nullptr) override {
    return ai::search_with_time_limit(
        *engine_, state, depth_limit, time_limit_ms, false, false, completed_depth);
  }

  std::string name() const override { return name_; }
};

class Ludii_ai_registry {
public:
  using Factory_fn= std::function<std::unique_ptr<Ludii_ai_engine>()>;

private:
  std::unordered_map<std::string, Factory_fn> factories_;

public:
  static const std::vector<std::string>& supported_ai_names() {
    static const std::vector<std::string> names{
        "Negamax_tt_sd2", "Negamax_tt", "Random"};
    return names;
  }

  static bool is_supported_ai(const std::string& ai_name) {
    const auto& names= supported_ai_names();
    return std::find(names.begin(), names.end(), ai_name) != names.end();
  }

  void register_engine(const std::string& ai_name, Factory_fn fn) {
    factories_[ai_name]= std::move(fn);
  }

  std::unique_ptr<Ludii_ai_engine> create(const std::string& ai_name) const {
    auto it= factories_.find(ai_name);
    if(it == factories_.end()) {
      throw std::runtime_error("AI class '" + ai_name +
                               "' is not compiled into this binary (compiled: " +
                               std::string(HLA_DNB_LUDII_AI_NAME) + ")");
    }
    return (it->second)();
  }

  static Ludii_ai_registry create_compiled_default() {
    Ludii_ai_registry registry;
    using Compiled_engine=
        ai::HLA_DNB_LUDII_AI_CLASS<HLA_DNB_LUDII_TT_SIZE, monitor::Dummy_stats>;
    registry.register_engine(HLA_DNB_LUDII_AI_NAME, []() {
      return std::make_unique<Ludii_ai_wrapper<Compiled_engine>>(HLA_DNB_LUDII_AI_NAME);
    });
    return registry;
  }
};

} // namespace hla_dnb::ludii
