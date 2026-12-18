# 引入伺服器專屬依賴 Replxx
cpmaddpackage(
  NAME replxx
  GITHUB_REPOSITORY AmokHuginnsson/replxx
  GIT_TAG master
)

# 定義執行檔
add_executable (server_main source/server_main.cpp)

# 為伺服器執行檔加入編譯與連結優化參數
target_compile_options (server_main PRIVATE -O3 -march=native -flto)
target_link_options (server_main PRIVATE -O3 -march=native -flto)

# 連結核心邏輯庫與 Replxx
target_link_libraries (server_main
  PRIVATE
  dots_and_boxes_lib
  replxx
  board_vision_lib
)
