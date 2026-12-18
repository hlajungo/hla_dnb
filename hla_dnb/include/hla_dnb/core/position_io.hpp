#pragma once
#include "hla_dnb/core/position.hpp"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <string>
namespace hla_dnb::core {
// 嚴格限制 json 別名的作用域
using json= nlohmann::json;
// 將 Position 序列化為 json 物件
static void save_position(const Position& st, json& j) {
  // 強制轉型 uint64_t，避免 128-bit edge_t 在 std::to_string 編譯失敗
  j["edges"]= std::to_string(static_cast<uint64_t>(st.edges));
  j["current_player"]= st.current_player;
  j["relative_score"]= st.relative_score;
}
// 將 json 物件反序列化為 Position
static bool load_position(Position& st, const json& j) {
  try {
    // 雙重相容：同時支援讀取字串格式與數字格式的 edges
    if(j["edges"].is_string()) {
      st.edges= static_cast<edge_t>(std::stoull(j["edges"].get<std::string>()));
    } else {
      st.edges= static_cast<edge_t>(j["edges"].get<uint64_t>());
    }
    st.current_player= j["current_player"].get<int>();
    // 相容新舊分數系統
    if(j.contains("relative_score")) {
      st.relative_score= j["relative_score"].get<int8_t>();
    } else if(j.contains("score_p0") && j.contains("score_p1")) {
      st.relative_score=
          static_cast<int8_t>(j["score_p0"].get<int>() - j["score_p1"].get<int>());
    } else {
      st.relative_score= 0;
    }
    return true;
  } catch(const std::exception& e) {
    std::cerr << "[Position_io Error] JSON 解析失敗: " << e.what() << "\n";
    return false;
  }
}
// 將 Position 儲存到指定檔案路徑
static bool save_position(const Position& st, const std::string& path) {
  json j;
  save_position(st, j);
  std::ofstream file(path);
  if(!file.is_open()) return false;
  file << j.dump(4);
  return true;
}
// 從指定檔案路徑讀取並還原為 Position
static bool load_position(Position& st, const std::string& path) {
  std::ifstream file(path);
  if(!file.is_open()) return false;
  json j;
  try {
    file >> j;
    return load_position(st, j);
  } catch(const std::exception& e) {
    std::cerr << "[Position_io Error] 檔案讀取或 JSON 格式錯誤: " << e.what() << "\n";
    return false;
  }
}
} // namespace hla_dnb::core
