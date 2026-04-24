#pragma once
#include <filesystem> // C++17 標準庫
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
using json= nlohmann::json;
namespace fs= std::filesystem;
/*
 */
namespace util {
/**
  * @brief 將 JSON 物件寫入檔案
  * * @param j 要寫入的 JSON 物件
  * @param filename 檔案路徑
  * @return true 寫入成功
  * @return false 開啟檔案失敗
  */
static bool json_to_file(const json& j, const std::string& filepath) {
  // 1. 處理路徑，確保父資料夾存在
  fs::path path(filepath);
  if(path.has_parent_path()) {
    fs::path parent= path.parent_path();
    // 如果資料夾不存在，就創建它 (包含多層資料夾，例如 data/user/saves)
    if(!fs::exists(parent)) {
      try {
        fs::create_directories(parent);
      } catch(const fs::filesystem_error& e) {
        std::cerr << "Error: Could not create directory " << parent << ": " << e.what()
                  << std::endl;
        return false;
      }
    }
  }
  // 2. 正常的寫入邏輯 (檔案會自動創建)
  std::ofstream file(filepath);
  if(!file.is_open()) {
    std::cerr << "Error: Unable to open file: " << filepath << std::endl;
    return false;
  }
  // 0 縮進
  file << j.dump();
  return true;
}
/**
 * @brief 從檔案讀取 JSON 物件
 * * @param filename 檔案路徑
 * @param j 用於接收數據的 JSON 物件參照
 * @return true 讀取並解析成功
 * @return false 開啟檔案失敗或 JSON 格式錯誤
 */
static bool file_to_json(const std::string& filename, json& j) {
  std::ifstream file(filename);
  if(!file.is_open()) {
    std::cerr << "Error: Unable to open file for reading: " << filename << std::endl;
    return false;
  }
  try {
    file >> j; // 透過 stream operator 直接解析
  } catch(const json::parse_error& e) {
    std::cerr << "Error: JSON parse error in " << filename << ": " << e.what()
              << std::endl;
    return false;
  }
  return true;
}
}; // namespace util
