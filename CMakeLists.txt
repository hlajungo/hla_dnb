cmake_minimum_required (VERSION 3.28.3)
project (hla_dnb VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

if(PROJECT_SOURCE_DIR STREQUAL PROJECT_BINARY_DIR)
  message(FATAL_ERROR "In-source builds not allowed. Create a build directory.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_COLOR_DIAGNOSTICS ON)

# ==========================================
# 1. 外部依賴庫 (CPM)
# ==========================================
include (cmake/CPM.cmake)

CPMAddPackage(
  NAME CLI11
  VERSION 2.3.2
  GITHUB_REPOSITORY CLIUtils/CLI11
)

cpmaddpackage(
  NAME nlohmann_json
  VERSION 3.11.2
  GITHUB_REPOSITORY nlohmann/json
)

cpmaddpackage(
  NAME doctest
  VERSION 2.4.11
  GITHUB_REPOSITORY doctest/doctest
)

# ==========================================
# 2. 全域編譯開關
# ==========================================
include(CTest)
option(TEST_VERBOSE "Enable verbose output for unit tests" OFF)
option(BUILD_BOARD_VISION "Build the OpenCV-based vision module" OFF)
option(BUILD_SERVER_MAIN "Build the Replxx-based server terminal" OFF)
option(BUILD_ALPHAZERO "Build the AlphaZero MCTS module" OFF)
option(BUILD_QT_STANDALONE1 "Build the Qt standalone UI module" OFF)
option(BUILD_LUDII "Build the Ludii CLI module" ON)

if(TEST_VERBOSE)
  message(STATUS "test_verbose is enabled.")
  add_compile_definitions(TEST_VERBOSE)
endif()

# ==========================================
# 3. 載入子專案 (建立靜態函式庫)
# ==========================================
# 核心模組無條件載入
add_subdirectory(hla_dnb)

if(BUILD_BOARD_VISION)
  message(STATUS "board_vision subprogram is enabled.")
  add_subdirectory(board_vision)
endif()

if(BUILD_SERVER_MAIN)
  message(STATUS "server_main subprogram is enabled.")
  add_subdirectory(server_main)
endif()

if(BUILD_ALPHAZERO)
  message(STATUS "alphazero subprogram is enabled.")
  add_subdirectory(alphazero)
endif()

if(BUILD_QT_STANDALONE1)
  message(STATUS "qt_standalone1 subprogram is enabled.")
  add_subdirectory(qt_standalone1)
endif()

if(BUILD_LUDII)
  message(STATUS "ludii subprogram is enabled.")
  add_subdirectory(ludii)
endif()

# ==========================================
# 4. 系統唯一進入點：主執行檔 (The ONLY Executable)
# ==========================================
add_executable(hla_dnb
  source/main.cpp
  source/completion.cpp
)

# 效能最佳化鐵律
set_property(TARGET hla_dnb PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
target_compile_options(hla_dnb PRIVATE -O3 -march=native)

# 給 main.cpp 所有模組的路徑
target_include_directories(hla_dnb PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/hla_dnb/include
    ${CMAKE_CURRENT_SOURCE_DIR}/board_vision/include
    ${CMAKE_CURRENT_SOURCE_DIR}/alphazero/include
    ${CMAKE_CURRENT_SOURCE_DIR}/ludii/include
)

# 核心庫無條件連結
target_link_libraries(hla_dnb PRIVATE hla_dnb_core)

# ==========================================
# 5. 優雅降級 (Graceful Degradation) 巨集與連結注入
# ==========================================
# 假設 board_vision 子專案產生的函式庫名稱為 board_vision
if(BUILD_BOARD_VISION)
    target_link_libraries(hla_dnb PRIVATE board_vision)
    target_compile_definitions(hla_dnb PRIVATE ENABLE_BOARD_VISION)
endif()

# 假設 alphazero 子專案產生的函式庫名稱為 alphazero
if(BUILD_ALPHAZERO)
    target_link_libraries(hla_dnb PRIVATE alphazero)
    target_compile_definitions(hla_dnb PRIVATE ENABLE_ALPHAZERO)
endif()

if(BUILD_LUDII)
    target_link_libraries(hla_dnb PRIVATE ludii)
    target_compile_definitions(hla_dnb PRIVATE ENABLE_LUDII)
endif()

# ==========================================
# 6. 解耦 CLI 路徑煙霧測試 (CTest)
# ==========================================
if(BUILD_TESTING)
    add_test(NAME cli_help_and_completion
        COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/test/cli/test_help_and_completion.sh" "$<TARGET_FILE:hla_dnb>"
    )
    add_test(NAME cli_validate
        COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/test/cli/test_validate.sh" "$<TARGET_FILE:hla_dnb>"
    )
    add_test(NAME cli_solve
        COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/test/cli/test_solve.sh" "$<TARGET_FILE:hla_dnb>"
    )
    add_test(NAME cli_trace_tree
        COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/test/cli/test_trace_tree.sh" "$<TARGET_FILE:hla_dnb>"
    )
    if(BUILD_LUDII)
        add_test(NAME cli_ludii
            COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/test/cli/test_ludii.sh" "$<TARGET_FILE:hla_dnb>"
        )
    endif()
endif()

