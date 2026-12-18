#include "ai/ai_concretefactory.hpp"
#include "mainwindow.hpp"
#include <QtWidgets/QApplication>
void register_all_ais() {
  auto& reg= AIRegistry::instance();
  // 註冊順序決定下拉選單的順序
  // 只保留目前支援的 AI 與人類玩家
  reg.registerType<Human_factory>();
  reg.registerType<Negamax_par_factory>();
}
int main(int argc, char* argv[]) {
  QApplication app(argc, argv);
  register_all_ais();
  // 設定全局皮膚
  // 統一跨平台設定
  app.setStyle("Fusion");
  Main_window w;
  w.show();
  return app.exec();
}
