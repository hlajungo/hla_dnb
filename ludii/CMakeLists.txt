set(HLA_DNB_LUDII_AI_CLASS "Negamax_tt_sd2" CACHE STRING "AI class compiled into ludii module")
set(HLA_DNB_LUDII_TT_SIZE "16777216" CACHE STRING "TT capacity compiled into ludii module")

file(WRITE "${CMAKE_BINARY_DIR}/build_manifest.txt"
    "CACHE_VERSION=2\nHEIGHT=${HLA_DNB_BOARD_H}\nWIDTH=${HLA_DNB_BOARD_W}\nAI=${HLA_DNB_LUDII_AI_CLASS}\nTT_SIZE=${HLA_DNB_LUDII_TT_SIZE}\n"
)

add_library(ludii STATIC source/ludii_entry.cpp)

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

target_link_libraries(ludii PUBLIC hla_dnb)
