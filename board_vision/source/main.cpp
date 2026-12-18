#include "Board_vision.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
int main(int argc, char* argv[]) {
  std::string image_path= "tmp_board.png";
  bool repeat_mode= false;
  // 解析命令列參數
  if(argc > 1) {
    std::string arg= argv[1];
    if(arg == "-r") {
      repeat_mode= true;
    } else {
      image_path= arg;
    }
  }
  // 如果沒有指定現成的圖片，就啟動截圖流程
  if(image_path == "tmp_board.png") {
    std::string geom_file= ".board_geometry.txt";
    std::string geometry;
    if(repeat_mode) {
      std::ifstream in(geom_file);
      if(in >> geometry) {
        std::cout << ">>> [模式] 重複上次的擷取區域: " << geometry << std::endl;
      } else {
        std::cerr << "[ERROR] 找不到上次的區域紀錄，請先不加 -r 執行一次來框選區域。"
                  << std::endl;
        return 1;
      }
    } else {
      std::cout << ">>> [模式] 手動截圖：請用滑鼠框選 Dots and Boxes 棋盤區域..."
                << std::endl;
      // 使用 slop 獲取格式化的幾何字串 (例如 800x600+100+100)，並存入檔案
      int ret= std::system(("slop -f '%wx%h+%x+%y' > " + geom_file).c_str());
      if(ret != 0) {
        std::cerr << "[ERROR] 框選被取消或失敗。" << std::endl;
        return 1;
      }
      std::ifstream in(geom_file);
      in >> geometry;
    }
    // 使用 ImageMagick 的 import 指令，針對剛剛取得的 geometry 進行瞬間截圖
    std::string cmd= "import -window root -crop " + geometry + " tmp_board.png";
    if(std::system(cmd.c_str()) != 0) {
      std::cerr << "[ERROR] 截圖失敗。" << std::endl;
      return 1;
    }
  }
  // 進入視覺辨識流程
  Board_vision vision(6, 6);
  std::vector<int> result= vision.get_board_state(image_path);
  if(result.empty()) {
    std::cerr << "[ERROR] 無法解析盤面，請確認截圖是否完整包含棋盤。" << std::endl;
    return 1;
  }
  std::cout << "[SUCCESS] Detected Board State:" << std::endl;
  std::cout << "[ ";
  for(size_t i= 0; i < result.size(); ++i) {
    std::cout << result[i] << (i == result.size() - 1 ? "" : ", ");
  }
  std::cout << " ]" << std::endl;
  std::cout << "[INFO] Total edges evaluated: " << result.size() << std::endl;
  return 0;
}
