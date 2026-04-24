#include "ai/ai_concretefactory.hpp"
#include "mainwindow.hpp"
#include <QtWidgets/QApplication>
void registerAllAIs() {
  auto& reg= AIRegistry::instance();
  // 註冊順序決定下拉選單的順序
  reg.registerType<HumanFactory>();
  reg.registerType<BasicMCTSFactory>();
  reg.registerType<BasicNegamaxFactory>();
  reg.registerType<NegamaxFactory>();
}
int main(int argc, char* argv[]) {
  QApplication app(argc, argv);
  registerAllAIs();
  // 設定全局皮膚
  // 統一跨平台設定
  app.setStyle("Fusion");
  MainWindow w;
  w.show();
  return app.exec();
}
