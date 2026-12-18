project (
  qt_standalone1
  VERSION 1.0.0
  LANGUAGES CXX
)

# 啟用 Qt 相關的自動生成工具
set (CMAKE_AUTOUIC ON)
set (CMAKE_AUTOMOC ON)
set (CMAKE_AUTORCC ON)

# c++ header
file (
  GLOB_RECURSE
  headers
  CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/include/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/include/*.hpp"
)

# c++ sources
file (
  GLOB_RECURSE
  sources
  CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/source/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/source/*.cu"
  "${CMAKE_CURRENT_SOURCE_DIR}/source/*.hpp"
)

# c++ modules
file (
  GLOB_RECURSE
  modules
  CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/source/*.cppm"
  "${CMAKE_CURRENT_SOURCE_DIR}/source/*.ixx"
)

# 尋找 Qt6
find_package (Qt6 REQUIRED COMPONENTS Core Widgets)

# 建立執行檔
add_executable (${PROJECT_NAME} ${sources})

# 設定 MSVC 編譯選項
target_compile_options (
  ${PROJECT_NAME} PUBLIC "$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/permissive->"
)

# 設定包含目錄
target_include_directories (
  ${PROJECT_NAME} PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
                         $<INSTALL_INTERFACE:include>
)

# 連結 Qt 與核心依賴
# 注意：直接連結 nlohmann_json::nlohmann_json 以及老大的核心庫 dots_and_boxes_lib
target_link_libraries (
  ${PROJECT_NAME} PUBLIC 
  Qt6::Core 
  Qt6::Widgets 
  dots_and_boxes_lib
  nlohmann_json::nlohmann_json
)

# 設定安裝規則
install (
  TARGETS ${PROJECT_NAME}
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)

install (FILES ${headers} DESTINATION include)
