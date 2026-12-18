# 引入 OpenCV
cpmaddpackage(
  NAME opencv
  VERSION 4.9.0
  GITHUB_REPOSITORY opencv/opencv
  GIT_TAG 4.9.0
  OPTIONS
  "BUILD_TESTS OFF"
  "BUILD_PERF_TESTS OFF"
  "BUILD_EXAMPLES OFF"
  "BUILD_DOCS OFF"
  "BUILD_opencv_apps OFF"
  "WITH_PYTHON OFF"
  "WITH_JAVA OFF"
  "BUILD_SHARED_LIBS OFF"
)

# 建立 Interface 庫
add_library (board_vision_lib INTERFACE)

# 設定標頭檔路徑
target_include_directories (board_vision_lib
  INTERFACE
    include
    ${opencv_SOURCE_DIR}/modules/core/include
    ${opencv_SOURCE_DIR}/modules/imgproc/include
    ${opencv_SOURCE_DIR}/modules/imgcodecs/include
    ${CMAKE_BINARY_DIR}
    ${opencv_BINARY_DIR}
)

# 連結 OpenCV 模組
target_link_libraries (board_vision_lib
  INTERFACE
  opencv_core
  opencv_imgproc
  opencv_imgcodecs
)

# ==========================================
# 測試工具：僅供內部驗證使用
# ==========================================
add_executable (vision_test source/main.cpp)

# 加入編譯與連結優化參數
target_compile_options (vision_test PRIVATE -O3 -march=native -flto)
target_link_options (vision_test PRIVATE -O3 -march=native -flto)

# 連結剛剛定義好的 Interface 庫
target_link_libraries (vision_test PUBLIC board_vision_lib)
