set(HLA_DNB_LUDII_AI_CLASS "Negamax_tt_sd2" CACHE STRING "AI class compiled into ludii module")
set(HLA_DNB_LUDII_TT_SIZE "16777216" CACHE STRING "TT capacity compiled into ludii module")

file(WRITE "${CMAKE_BINARY_DIR}/build_manifest.txt"
    "CACHE_VERSION=2\nHEIGHT=${HLA_DNB_BOARD_H}\nWIDTH=${HLA_DNB_BOARD_W}\nAI=${HLA_DNB_LUDII_AI_CLASS}\nTT_SIZE=${HLA_DNB_LUDII_TT_SIZE}\n"
)

add_library(ludii STATIC source/cli/register_cli.cpp)

target_compile_options(ludii PRIVATE -O3 -march=native)

target_include_directories(ludii PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_compile_definitions(ludii PUBLIC
    HLA_DNB_LUDII_AI_CLASS=${HLA_DNB_LUDII_AI_CLASS}
    HLA_DNB_LUDII_AI_NAME=\"${HLA_DNB_LUDII_AI_CLASS}\"
    HLA_DNB_LUDII_TT_SIZE=${HLA_DNB_LUDII_TT_SIZE}
    HLA_DNB_COMPILED_BOARD_H=${HLA_DNB_BOARD_H}
    HLA_DNB_COMPILED_BOARD_W=${HLA_DNB_BOARD_W}
    HLA_DNB_BUILD_DIR=\"${CMAKE_BINARY_DIR}\"
)

target_link_libraries(ludii PUBLIC hla_dnb_core)

if(BUILD_TESTING)
    add_executable(test_ludii_5x5 test/test_ludii_5x5.cpp)
    target_compile_options(test_ludii_5x5 PRIVATE -O3 -march=native)
    target_include_directories(test_ludii_5x5 PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/hla_dnb/include
    )
    target_compile_definitions(test_ludii_5x5 PRIVATE
        DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
        HLA_DNB_BOARD_H=5
        HLA_DNB_BOARD_W=5
        HLA_DNB_ENABLE_TT=$<BOOL:${HLA_DNB_ENABLE_TT}>
        HLA_DNB_ENABLE_TT_CUTOFF=$<BOOL:${HLA_DNB_ENABLE_TT_CUTOFF}>
        HLA_DNB_ENABLE_SUBBOARD_ISO=$<BOOL:${HLA_DNB_ENABLE_SUBBOARD_ISO}>
        HLA_DNB_ENABLE_TT_MOVE_ORDERING=$<BOOL:${HLA_DNB_ENABLE_TT_MOVE_ORDERING}>
        HLA_DNB_ENABLE_DEG3012_ORDERING=$<BOOL:${HLA_DNB_ENABLE_DEG3012_ORDERING}>
        HLA_DNB_ENABLE_SPIRAL_ORDERING=$<BOOL:${HLA_DNB_ENABLE_SPIRAL_ORDERING}>
        HLA_DNB_ENABLE_STUCKBOARD_CUTOFF=$<BOOL:${HLA_DNB_ENABLE_STUCKBOARD_CUTOFF}>
        HLA_DNB_ENABLE_STUCKBOARD_MOVE_FILTERING=$<BOOL:${HLA_DNB_ENABLE_STUCKBOARD_MOVE_FILTERING}>
    )
    target_link_libraries(test_ludii_5x5 PRIVATE doctest::doctest)
    add_test(NAME test_ludii_5x5 COMMAND test_ludii_5x5)
endif()
