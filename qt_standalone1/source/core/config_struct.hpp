#pragma once
#include <QtCore/QString>
#include <QtCore/QVariantMap>
/*
 */
struct Player_config {
  QString type;       // "Human", "MCTS", "Negamax"
  QVariantMap params; // 通用參數包，例如 {"iterations": 1000, "depth": 4}
};
