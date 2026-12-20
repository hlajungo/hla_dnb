# ==========================================
# 1. 核心編譯期參數 (JIT 會覆寫這些預設值)
# ==========================================
set(HLA_DNB_BOARD_H "3" CACHE STRING "Board Height")
set(HLA_DNB_BOARD_W "3" CACHE STRING "Board Width")
set(HLA_DNB_STUCK_BOARD_THRESHOLD "9999" CACHE STRING "Threshold for Stuckboard pruning")
set(HLA_DNB_NUM_THREADS "1" CACHE STRING "Number of threads for search")

# 接收 JIT 傳遞的動態變數 (如果沒有傳，就不設定)
if(DEFINED HLA_DNB_AI1_CLASS)
    add_compile_definitions(HLA_DNB_AI1_CLASS=${HLA_DNB_AI1_CLASS})
endif()
if(DEFINED HLA_DNB_AI1_TT_SIZE)
    add_compile_definitions(HLA_DNB_AI1_TT_SIZE=${HLA_DNB_AI1_TT_SIZE})
endif()
if(DEFINED HLA_DNB_AI2_CLASS)
    add_compile_definitions(HLA_DNB_AI2_CLASS=${HLA_DNB_AI2_CLASS})
endif()
if(DEFINED HLA_DNB_AI2_TT_SIZE)
    add_compile_definitions(HLA_DNB_AI2_TT_SIZE=${HLA_DNB_AI2_TT_SIZE})
endif()

# === 關燈測試 (Ablation Study) 開關 ===
option(HLA_DNB_ENABLE_TT "Enable Transposition Table" ON)
option(HLA_DNB_ENABLE_TT_CUTOFF "Enable TT Cutoff" ON)
option(HLA_DNB_ENABLE_SUBBOARD_ISO "Enable Subboard Isomorphic Filter" ON)
option(HLA_DNB_ENABLE_TT_MOVE_ORDERING "Enable TT Move Ordering" ON)
option(HLA_DNB_ENABLE_DEG3012_ORDERING "Enable Deg3012 Ordering" ON)
option(HLA_DNB_ENABLE_SPIRAL_ORDERING "Enable Spiral Ordering" ON)
option(HLA_DNB_ENABLE_STUCKBOARD_CUTOFF "Enable Stuckboard Cutoff" ON)
option(HLA_DNB_ENABLE_STUCKBOARD_MOVE_FILTERING "Enable Stuckboard Move Filtering" ON)

# ==========================================
# 2. HLA DNB 核心靜態函式庫 (STATIC Library)
# ==========================================
# 自動收集 ai、cli、run、trace 與 monitor 目錄下的所有實作檔
file(GLOB_RECURSE HLA_DNB_SOURCES CONFIGURE_DEPENDS
    "source/ai/*.cpp"
    "source/cli/*.cpp"
    "source/run/*.cpp"
    "source/trace/*.cpp"
    "source/monitor/*.cpp"
)

# 宣告為實體靜態函式庫
add_library(hla_dnb_core STATIC ${HLA_DNB_SOURCES})

target_include_directories(hla_dnb_core PUBLIC 
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

# 連結第三方庫 (請確保上層 CMake 已匯入這些套件)
target_link_libraries(hla_dnb_core PUBLIC nlohmann_json::nlohmann_json CLI11::CLI11)

# 注入帶前綴的巨集
target_compile_definitions(hla_dnb_core PUBLIC
    PROJECT_ROOT_DIR=\"${CMAKE_SOURCE_DIR}\"
    HLA_DNB_BOARD_H=${HLA_DNB_BOARD_H}
    HLA_DNB_BOARD_W=${HLA_DNB_BOARD_W}
    HLA_DNB_STUCK_BOARD_THRESHOLD=${HLA_DNB_STUCK_BOARD_THRESHOLD}
    HLA_DNB_NUM_THREADS=${HLA_DNB_NUM_THREADS}
    HLA_DNB_ENABLE_TT=$<BOOL:${HLA_DNB_ENABLE_TT}>
    HLA_DNB_ENABLE_TT_CUTOFF=$<BOOL:${HLA_DNB_ENABLE_TT_CUTOFF}>
    HLA_DNB_ENABLE_SUBBOARD_ISO=$<BOOL:${HLA_DNB_ENABLE_SUBBOARD_ISO}>
    HLA_DNB_ENABLE_TT_MOVE_ORDERING=$<BOOL:${HLA_DNB_ENABLE_TT_MOVE_ORDERING}>
    HLA_DNB_ENABLE_DEG3012_ORDERING=$<BOOL:${HLA_DNB_ENABLE_DEG3012_ORDERING}>
    HLA_DNB_ENABLE_SPIRAL_ORDERING=$<BOOL:${HLA_DNB_ENABLE_SPIRAL_ORDERING}>
    HLA_DNB_ENABLE_STUCKBOARD_CUTOFF=$<BOOL:${HLA_DNB_ENABLE_STUCKBOARD_CUTOFF}>
    HLA_DNB_ENABLE_STUCKBOARD_MOVE_FILTERING=$<BOOL:${HLA_DNB_ENABLE_STUCKBOARD_MOVE_FILTERING}>
)
