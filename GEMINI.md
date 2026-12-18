# GEMINI.md — 專案開發指南與強制規範

本文件供協作開發與 AI 代理參考，記錄 `hla_dnb` 專案的現有檔案架構、編譯方式、Dots and Boxes 搜尋核心介面，以及必須嚴格遵守的開發規則。

---

## 1. 現有檔案架構與編譯方式

### 1.1 專案目錄結構

- **根目錄 (`./`)**
  - `CMakeLists.txt`：唯一根建置設定檔（C++20、禁止 in-source build、透過 `cmake/CPM.cmake` 管理 `CLI11`、`nlohmann_json`、`doctest`），產出唯一主執行檔 `build/bin/dnb_hla`（啟用 IPO/LTO 與 `-O3 -march=native`）。
  - `source/main.cpp`：系統唯一 CLI 進入點，透過 `CLI11` 呼叫 `hla_dnb::cli::register_cli(app)` 註冊子指令（目前啟用 `validate`、`trace_tree`、`solve`，並搭配對應的 `_internal_*` JIT Worker 隱藏指令）。
- **核心模組 (`hla_dnb/`)**
  - `hla_dnb/CMakeLists.txt`：定義靜態函式庫 `hla_dnb`（`build/lib/libhla_dnb.a`），自動收集 `source/cli/*.cpp`、`source/run/*.cpp`、`source/trace/*.cpp`、`source/monitor/*.cpp`。
  - `hla_dnb/include/hla_dnb/core/`：棋盤編譯期參數（`board_config.hpp`：`BOARD_H`、`BOARD_W`）、位元棋盤與狀態（`position.hpp`：`Position`、`Move`、`edge_t`）、固定容量容器（`fixed_vector.hpp`）、盤面 I/O（`position_io.hpp`）。
  - `hla_dnb/include/hla_dnb/ai/`：Header-only 模板搜尋引擎。現行 JIT 已整合 `negamax_tt.hpp` 與 `negamax_tt_sd2.hpp`；共用結構定義於 `ai_global.hpp` 與 `ai_config.hpp`；另有其他搜尋變體或早期介面實驗檔（`negamax*.hpp`、`basic_mcts.hpp`、`random.hpp`、`ai_adapter.hpp`）。
  - `hla_dnb/include/hla_dnb/eval/`：盤面評估、著法排序與剪枝模組（`board_isomorphic.hpp`、`subboard.hpp`、`subboard_isomorphic.hpp`、`order_move.hpp`、`stuckboard.hpp`、`sd2_eval.hpp`、`nimstring.hpp`、`subgame_encoder.hpp`）。
  - `hla_dnb/include/hla_dnb/tt/`：置換表（Transposition Table）與雜湊（`tt_global.hpp`、`tt.hpp`、`tt_isomorphic.hpp`、`tt_par.hpp`、`tt_subboard_par.hpp`、`tt_subboard_stuckboard_par.hpp`、`nimstring_tt.hpp`）。
  - `hla_dnb/include/hla_dnb/monitor/`：零成本統計與追蹤器（`dummy_stats.hpp`、`monitor_stats.hpp`、`timing_stats.hpp`、`trace_tree_stats.hpp`、`tt_stats.hpp`、`stuck_board_stats.hpp`）。
  - `hla_dnb/include/hla_dnb/jit/`、`cli/`、`run/`、`trace/`：JIT 參數封裝（`Jit_board`、`Jit_ai`）、CLI 參數解析、JIT Worker 調度與執行、搜尋樹追蹤。
  - `hla_dnb/source/`：上述 CLI/Run/Trace/Monitor 實作檔與獨立實驗/工具程式。
  - `hla_dnb/test/`：核心單元測試（`test_game_logic.cpp`、`test_order_move.cpp`、`test_stuckboard.cpp`、`test_subboard*.cpp` 等）。
- **選用子模組（預設皆為 `OFF`，由根 `CMakeLists.txt` 控制）**
  - `alphazero/`（`BUILD_ALPHAZERO`）：AlphaZero MCTS / ONNX 推論與 Python 訓練腳本。
  - `board_vision/`（`BUILD_BOARD_VISION`）：OpenCV 棋盤視覺辨識。
  - `server_main/`（`BUILD_SERVER_MAIN`）：Replxx 互動終端。
  - `qt_standalone1/`（`BUILD_QT_STANDALONE1`）：Qt 桌面介面。
- **其他目錄**
  - `docs/`：`architecture.md`、`CLI_USAGE.md`、`ALGORITHM.md`。
  - `web_viewer/`：搜尋樹與追蹤結果的網頁視覺化工具。
  - `script/`：基準測試與繪圖腳本（`run_bench.sh`、`run_ablation.sh`、`plot*.py`）。
  - `board_data/`、`cmake/`：測試盤面 JSON 與 CPM 腳本。

### 1.2 編譯與執行方式

本專案**不使用 Makefile**，採用 **CMake (>= 3.28.3) + Ninja**，並強制使用 **out-of-source build**（不可於根目錄直接執行建置）。

- **標準建置指令**：
  ```bash
  cmake -S . -B build -G Ninja
  cmake --build build --target dnb_hla
  ```
- **常用 CMake 編譯期參數**：
  - 選用子模組與測試開關（預設 `OFF`）：
    - `BUILD_BOARD_VISION`、`BUILD_SERVER_MAIN`、`BUILD_ALPHAZERO`、`BUILD_QT_STANDALONE1`、`TEST_VERBOSE`
  - 棋盤與搜尋設定（亦供 JIT Worker 動態注入）：
    - `HLA_DNB_BOARD_H`（預設 `3`）、`HLA_DNB_BOARD_W`（預設 `3`）
    - `HLA_DNB_STUCK_BOARD_THRESHOLD`（預設 `9999`）、`HLA_DNB_NUM_THREADS`（預設 `1`）
    - `HLA_DNB_AI1_CLASS`、`HLA_DNB_AI1_TT_SIZE`、`HLA_DNB_AI2_CLASS`、`HLA_DNB_AI2_TT_SIZE`
  - Ablation 關燈測試開關（預設 `ON`）：
    - `HLA_DNB_ENABLE_TT`、`HLA_DNB_ENABLE_TT_CUTOFF`、`HLA_DNB_ENABLE_SUBBOARD_ISO`
    - `HLA_DNB_ENABLE_TT_MOVE_ORDERING`、`HLA_DNB_ENABLE_DEG3012_ORDERING`、`HLA_DNB_ENABLE_SPIRAL_ORDERING`
    - `HLA_DNB_ENABLE_STUCKBOARD_CUTOFF`、`HLA_DNB_ENABLE_STUCKBOARD_MOVE_FILTERING`
- **Master-Worker JIT 執行機制**：
  - 執行 `./build/bin/dnb_hla <validate|solve|trace_tree> ...` 時，主程式會在暫存目錄 `build_worker_<PID>` 呼叫 `cmake -G Ninja` 將棋盤尺寸、AI 類別與 TT 大小作為編譯期巨集注入，編譯出特化 Worker 執行 `_internal_*` 指令，任務完成後自動清除暫存目錄。

### 1.3 Dots and Boxes 搜尋核心介面

- **棋盤與狀態（`hla_dnb::core::Position`，定義於 `hla_dnb/include/hla_dnb/core/position.hpp`）**
  - 依據編譯期常數 `BOARD_H`、`BOARD_W` 決定型別：`<= 5x5` 使用 `edge_t = uint64_t`；`<= 7x7` 使用 `unsigned __int128`。
  - 核心成員欄位：
    - `edge_t edges`：位元棋盤（低位為水平邊 `NUM_H_EDGES`，高位為垂直邊 `NUM_V_EDGES`）。
    - `relative_score_t relative_score`：P1 - P2 相對分數。
    - `bool current_player`：`0` 代表 P1，`1` 代表 P2。
  - 核心操作：`get_legal_moves()`、`is_terminal()`、`make_move(int edge_idx)`（回傳得分數，未得分時自動換手）、`try_make_move(...)`、`pop_lsb(...)`、`edge_to_move(...)` / `move_to_edge(...)`。
- **搜尋引擎介面（`hla_dnb::ai`，定義於 `ai_global.hpp`、`negamax_tt.hpp`、`negamax_tt_sd2.hpp`）**
  - Header-only 模板類別：`template<size_t TT_CAPACITY = 1 << 24, typename Tracker = monitor::Dummy_stats> class Negamax_tt`（及 `Negamax_tt_sd2` 等）。
  - 統一搜尋入口：
    ```cpp
    Search_result get_search_result(const core::Position& root_state, int depth_limit,
        bool find_all_score = false, bool extract_path = true);
    ```
  - 回傳結構 `hla_dnb::ai::Search_result`：包含 `best_move`、`best_score`、`all_move_scores`（所有合法步分數）、`best_path`（PV 路徑）。
  - 其他公開介面：`get_stats()`、`save_tt_to_disk(...)` / `load_tt_from_disk(...)`、`set_time_limit(int seconds)` / `clear_time_limit()`（超時由 Watchdog 觸發 `Timeout_exception`）。
- **置換表介面（`hla_dnb::tt`，定義於 `tt_global.hpp`、`tt_isomorphic.hpp`）**
  - `TT_out { value, depth, bound (NO/EXACT/UPPER/LOWER), best_move }` 與 `TT_isomorphic::get_canonical_info(state)`。
- **架構相容性備註**：部分早期標頭檔（如 `ai_adapter.hpp`、`negamax_tt_subboard_stuckboard_par.hpp`）仍保留舊版 `Game_state` / `game_logic` 介面，與現行 `hla_dnb::core::Position` 命名空間不同；任何異動前須確認目標檔案屬於現行架構或舊版實驗檔。

---

## 2. 強制規則（Mandatory Rules）

> [!CAUTION]
> 以下規則為最高優先級約束，所有開發與 AI 協助過程皆須無條件遵守：

1. **單步執行原則**：每次只執行使用者明確指定的一個步驟，嚴禁自行延伸、合併執行或提前進行後續未指定的步驟。
2. **修改前必先提案並等待明確同意**：在新增、修改或刪除任何檔案之前，必須先清楚列出完整的「修改計畫」與「影響範圍（包含受影響的檔案、介面與行為）」，並等待使用者明確同意後方可動手修改。
3. **嚴禁擅自重構既有核心搜尋演算法**：嚴禁在未經使用者明確授權的情況下，重構、改寫、簡化或「順手最佳化」任何既有的核心搜尋演算法（包含 `hla_dnb/include/hla_dnb/ai/`、`eval/`、`tt/`、`core/` 下的搜尋邏輯、剪枝策略、同構映射、置換表與棋盤狀態操作）。

---

## 3. Ludii 對弈 CLI 開發鐵律

開發獨立 Ludii 對弈 CLI 入口程式時，須嚴格遵守以下四項開發鐵律：

1. **執行檔介面**：維持單一主執行檔 `build/bin/dnb_hla`（透過 `ludii/` 靜態函式庫與 `ENABLE_LUDII` 掛載子指令，不額外產生第二個執行檔），指令介面為 `./build/bin/dnb_hla ludii <ludii_port> <player_id> [-H <h>] [-W <w>] [--ai <class>] [--ai_tt_size <size>]`（`player_id` 為 `0` 代表先手、`1` 代表後手；程式內部須自動加 1 轉換為 Ludii 協定的 `"player 1"` 與 `"player 2"`，收到 `"player 0"` 則視為對局結束）。支援多版本 JIT 快取 `build/jit/<config_key>/dnb_hla`，可用 AI 類別、巨集與架構細節詳見 [docs/architecture.md](docs/architecture.md)。
2. **Reply Port 自動分配**：因為 Ludii `LocalFunctions$1` 的 `substring(0, 4)` 僅支援 4 位數 Port，客戶端啟動時須在 `5001..9999` 範圍內自動尋找並 `bind` 第一個可用的 TCP Port 作為 `reply_port`，以支援多開 AI 同時連線而不碰撞。
3. **嚴格保護核心**：不得修改現有任何搜尋演算法、評估函式或核心盤面資料結構（`hla_dnb/include/hla_dnb/core/`、`ai/`、`eval/`、`tt/`），僅透過新增獨立的 Ludii Adapter 模組呼叫既有搜尋介面。
4. **輪詢與回合控制**：依 Ludii `DataInputStream.readUTF()` / `DataOutputStream.writeUTF()` 協定使用 Big-Endian 2-byte 長度前綴的 UTF-8 收發；輪詢 `player` 狀態（每次間隔約 50ms 避免塞滿 5000 佇列），輪到己方 `player_id` 時查詢 `legal` 並呼叫搜尋函式送出 `move <index>`。
