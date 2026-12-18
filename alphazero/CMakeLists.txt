# 下載並配置 ONNX Runtime (Linux x64 預編譯版本)
include(FetchContent)
FetchContent_Declare(
  onnxruntime
  URL https://github.com/microsoft/onnxruntime/releases/download/v1.19.2/onnxruntime-linux-x64-gpu-1.19.2.tgz
)
FetchContent_MakeAvailable(onnxruntime)

# ==========================================
# AlphaZero MCTS 模組
# ==========================================

# 建立 Interface 庫 (因 Mcts_az 主要是標頭檔實作)
add_library (alphazero_lib INTERFACE)

# 設定標頭檔路徑
target_include_directories (alphazero_lib
  INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_include_directories(alphazero_lib INTERFACE ${onnxruntime_SOURCE_DIR}/include)
# 連結全域依賴與核心邏輯
target_link_libraries (alphazero_lib
  INTERFACE
    nlohmann_json::nlohmann_json
    dots_and_boxes_lib
)
target_link_libraries(alphazero_lib INTERFACE ${onnxruntime_SOURCE_DIR}/lib/libonnxruntime.so)

# ==========================================
# 主程式：AlphaZero 產生數據或對弈的進入點
# ==========================================
add_executable (alphazero_main source/main.cpp)

# 加入編譯與連結優化參數 (MCTS 模擬速度極度依賴這些硬體級別的優化)
target_compile_options (alphazero_main PRIVATE -O3 -march=native -flto)
target_link_options (alphazero_main PRIVATE -O3 -march=native -flto)

# 連結剛剛定義好的 Interface 庫
target_link_libraries (alphazero_main PUBLIC alphazero_lib)

# ==========================================
# 整合的單元測試 (Unit Tests)
# ==========================================

# 透過 CPM 引入 doctest 測試框架
cpmaddpackage(
  NAME doctest
  VERSION 2.4.11
  GITHUB_REPOSITORY doctest/doctest
)

# 自動收集 test 目錄下的所有 .cpp 檔案
# 加上 CONFIGURE_DEPENDS 確保未來你新增檔案時，Ninja 會自動重新生成依賴！
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS "test/*.cpp")

# 將收集到的變數傳給 add_executable
add_executable (alphazero_tests ${TEST_SOURCES})

# 加入優化參數
target_compile_options (alphazero_tests PRIVATE -O3 -march=native -flto)
target_link_options (alphazero_tests PRIVATE -O3 -march=native -flto)

# 連結你的 C++ 核心與 doctest
target_link_libraries (alphazero_tests PUBLIC alphazero_lib doctest::doctest)

# ==========================================
# Python 綁定模組 (Pybind11)
# ==========================================

# 1. 確保系統有安裝 Python 開發環境 (Python 3.6+)
# (如果找不到，請在終端機安裝：sudo apt install python3-dev)
find_package(Python COMPONENTS Interpreter Development REQUIRED)

# 2. 透過 CPM 下載 pybind11
cpmaddpackage(
  NAME pybind11
  VERSION 2.11.1
  GITHUB_REPOSITORY pybind/pybind11
)

# 3. 建立 Python 擴展庫 (.so 檔)
# 注意：這裡使用的是 pybind11_add_module，而不是傳統的 add_library
# 這裡將編譯出的模組命名為 alphazero_core (必須與 PYBIND11_MODULE 的名字完全一致)
pybind11_add_module(alphazero_core source/pybind.cpp)

# 4. 連結你的 C++ 核心與加入優化參數
target_compile_options(alphazero_core PRIVATE -O3 -march=native -flto)
target_link_options(alphazero_core PRIVATE -O3 -march=native -flto)

target_link_libraries(alphazero_core PRIVATE alphazero_lib)
#target_include_directories(alphazero_lib PUBLIC ${onnxruntime_SOURCE_DIR}/include)
#target_link_libraries(alphazero_lib PUBLIC ${onnxruntime_SOURCE_DIR}/lib/libonnxruntime.so)
target_link_libraries(alphazero_core PRIVATE ${onnxruntime_SOURCE_DIR}/lib/libonnxruntime.so)

###################
# 加入實戰對弈的可執行檔
####################
add_executable(play_game source/play.cpp)

target_link_libraries(play_game PRIVATE
  alphazero_lib
  ${onnxruntime_SOURCE_DIR}/lib/libonnxruntime.so
)

