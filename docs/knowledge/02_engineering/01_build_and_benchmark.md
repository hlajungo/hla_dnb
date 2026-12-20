# 01 建置流程、JIT 調度與基準測試（Build & Benchmark）

> **知識 DAG 定位**：工程工具鏈層
> **前置閱讀**：[00 專案總覽](../00_base/00_overview.md)、[00 CLI 架構與 AI 註冊中心](00_cli_and_registry.md)、[02 搜尋演算法與對稱性正規化](../01_domain/02_search_and_symmetry.md)
> **延伸導讀**：[差距清單與演進路線](../03_decisions/00_known_gaps_and_roadmap.md)、[ADR-006](../03_decisions/01_adr_log.md#adr-006解除-jit-編譯對呼叫者工作目錄cwd的耦合)

---

## 1. CMake + Ninja 標準建置流程

本專案**不使用 Makefile**，採用 **CMake (>= 3.28.3) + Ninja**，並強制 **out-of-source build**（根 `CMakeLists.txt` 會直接拒絕 in-source build）。

### 1.1 基本建置指令

```bash
cmake -S . -B build -G Ninja
cmake --build build --target hla_dnb
```

- **語言標準與最佳化**：C++20、啟用 `INTERPROCEDURAL_OPTIMIZATION`（IPO/LTO）、編譯旗標 `-O3 -march=native`。
- **外部依賴（CPM）**：透過 `cmake/CPM.cmake` 管理 `CLI11 (2.3.2)`、`nlohmann_json (3.11.2)`、`doctest (2.4.11)`，離線或 JIT 編譯時共用 `.cpm_cache` 避免重複下載。

### 1.2 常用 CMake 編譯期參數

| 類別 | 參數名稱 | 預設值 | 說明 |
| :--- | :--- | :---: | :--- |
| **子專案開關** | `BUILD_LUDII` | `ON` | 啟用 `ludii` 對弈模組（注入 `ENABLE_LUDII`） |
| | `BUILD_ALPHAZERO`、`BUILD_BOARD_VISION`、`BUILD_SERVER_MAIN`、`BUILD_QT_STANDALONE1` | `OFF` | 各選用子專案開關 |
| | `TEST_VERBOSE` | `OFF` | 單元測試詳細輸出 |
| **棋盤與執行** | `HLA_DNB_BOARD_H`、`HLA_DNB_BOARD_W` | `3`、`3` | 編譯期棋盤尺寸 |
| | `HLA_DNB_STUCK_BOARD_THRESHOLD`、`HLA_DNB_NUM_THREADS` | `9999`、`1` | 舊版 Stuckboard 閾值與執行緒數 |
| **JIT 動態注入** | `HLA_DNB_AI1_CLASS`、`HLA_DNB_AI1_TT_SIZE`<br>`HLA_DNB_AI2_CLASS`、`HLA_DNB_AI2_TT_SIZE` | 未定義 | 供 `validate`、`solve`、`trace_tree` Worker 實例化指定 AI |
| | `HLA_DNB_LUDII_AI_CLASS`、`HLA_DNB_LUDII_TT_SIZE` | `Negamax_tt_sd2`、`16777216` | 供 `ludii` 模組單一實例化指定 AI |
| **消融測試開關** | `HLA_DNB_ENABLE_TT`、`HLA_DNB_ENABLE_TT_CUTOFF`、`HLA_DNB_ENABLE_SUBBOARD_ISO`、`HLA_DNB_ENABLE_TT_MOVE_ORDERING`、`HLA_DNB_ENABLE_DEG3012_ORDERING`、`HLA_DNB_ENABLE_SPIRAL_ORDERING`、`HLA_DNB_ENABLE_STUCKBOARD_CUTOFF`、`HLA_DNB_ENABLE_STUCKBOARD_MOVE_FILTERING` | `ON` | 關燈測試（Ablation Study）編譯期開關 |

---

## 2. 兩套 JIT 特化架構與根目錄重定位原則

為釋放編譯期常數摺疊（`BOARD_H`、`BOARD_W`、`TT_CAPACITY`、`Tracker`），系統採用兩套互補的 JIT 編譯調度機制：

### 2.1 核心工具臨時 Worker JIT（`validate` / `solve` / `trace_tree`）

1. 主程式將執行期 CLI 參數封裝為 `Jit_board` 與 `Jit_ai`。
2. 在暫存目錄 `build_worker_<PID>` 執行 `cmake -S <project_root> -B <build_worker_dir> -G Ninja ...` 注入巨集並建置特化執行檔。
3. 呼叫該 Worker 的隱藏指令（`_internal_validate` / `_internal_solve` / `_internal_trace_tree`）完成運算。
4. 任務結束後自動刪除 `build_worker_<PID>`。

### 2.2 JIT 工作目錄解耦原則（重要，見 [ADR-006](../03_decisions/01_adr_log.md#adr-006解除-jit-編譯對呼叫者工作目錄cwd的耦合)）

> **歷史陷阱**：早期 `run_trace_tree.cpp` 寫死 `cmake -S . -B build_worker_<PID>` 且使用相對路徑 `.cpm_cache`。當使用者在子目錄（如 `work/`）執行 `../build/bin/hla_dnb trace_tree ...` 時，CMake 會將 `work/` 誤判為專案根目錄並因找不到 `CMakeLists.txt` 而失敗。

所有 JIT 呼叫點（`trace_tree`、`solve`、`validate`、`ludii`）皆須遵守以下鐵律：
1. **明確定位專案根目錄**：使用編譯期注入的 `PROJECT_ROOT_DIR`（或輔以 `/proc/self/exe` 定位），以 `-S "<project_root>" -B "<build_worker_dir>"` 與 `-DCPM_SOURCE_CACHE="<project_root>/.cpm_cache"` 觸發 CMake，**嚴禁依賴 `-S .`**。
2. **保留呼叫者相對路徑語意**：使用者傳入的輸出／日誌相對路徑（如 `--out result.bin`、`--log err.log`）必須仍相對於**原呼叫者 CWD** 解析（不可因切換目錄而寫到專案根目錄下）。

### 2.3 Ludii 多版本 JIT 快取架構（`ludii`）

為避免重複切換棋盤大小或 AI 時反覆編譯，同時支援多開 AI 對弈：
- **快取鍵值（`config_key`）**：`<H>x<W>_<AI>_tt<LOG2>`（如 `5x5_Negamax_tt_sd2_tt24`、`2x2_Random_tt0`）。
- **快取位置**：`<BUILD_DIR>/jit/<config_key>/hla_dnb` 搭配 `build_manifest.txt`（含 `CACHE_VERSION=2` 與編譯期參數）。
- **新鮮度檢查（`is_cache_fresh`）**：比對快取執行檔 mtime 與 `CMakeLists.txt`、`ludii/`、`source/`、`hla_dnb/include/` 最新原始碼修改時間；原始碼更新時自動重編。
- **跨程序併發鎖**：使用 `flock` 鎖定 `<BUILD_DIR>/.ludii_jit.lock`，以暫存檔 + `fs::rename` 原子寫入快取檔，避免多開程序互相踩踏。
- **防無限重啟**：透過環境變數 `HLA_DNB_LUDII_REEXEC=1` 搭配 `execv()` 原地切換為目標執行檔；若切換後參數仍不符即中止報錯。

---

## 3. 統計隔離原則（零成本抽象）

搜尋引擎透過編譯期模板參數 `Tracker` 掛載統計器，避免在高效能搜尋迴圈（Hot Path）中引入執行期 `if` 判斷或虛函式呼叫：

| 統計器類別 | 標頭檔 | 效能開銷 | 適用場景 |
| :--- | :--- | :---: | :--- |
| **`Dummy_stats`** | `monitor/dummy_stats.hpp` | **0（完全內聯消除）** | 正式對弈（`ludii`）、雙盲驗證（`validate`）、純牆鐘基準測試（`solve --stats Dummy_stats`） |
| **`Timing_stats`** | `monitor/timing_stats.hpp` | 極低（僅起訖兩次 `steady_clock`） | 量測真實搜尋耗時（無節點計數干擾） |
| **`Monitor_stats`** | `monitor/monitor_stats.hpp` | **高**（每節點計數 + `std::unordered_set<uint64_t>` 去重） | 深入剖析有效分支因子（EBF）、各深度截斷位置、TT 命中率與唯一盤面數 |
| **`Trace_tree_stats`** | `monitor/trace_tree_stats.hpp` | 極高（完整記錄 DAG 節點、同構遮罩與存取事件並寫檔） | `trace_tree` 搭配 `web_viewer/` 進行演算法除錯與視覺化分析 |

> **基準測試鐵律**：比較絕對求解速度（時間 / NPS）時，**必須使用 `Dummy_stats` 或 `Timing_stats`**，切勿將開啟 `Monitor_stats`（特別是其 `unique_state_set` 雜湊集合插入開銷）的耗時當作引擎真實速度。

---

## 4. 驗證、基準與消融測試工具

### 4.1 雙盲隨機驗證（`validate`）

- 採**組合數加權抽樣**：以 $\binom{\text{NUM\_EDGES}}{E}$ 作為 `std::discrete_distribution` 權重抽取空邊數 $E \in [1, E_{\max}]$，使抽樣密度對齊真實博弈樹寬度，避免過度集中在微不足道的淺殘局。
- 一旦發現 `AI1` 與 `AI2` 根節點分數不一致，立刻啟動 **`find_minimal_mismatch`**，沿分數分歧的著法一路下潛至「所有子節點分數一致、但父節點分數不同」的最小錯誤節點，並將盤面十六進位碼與 seed 寫入 `--log`。

### 4.2 腳本目錄（`script/`）

- `script/run_bench.sh`、`script/run_ablation.sh`：基準測試與逐項關燈消融腳本（註：舊腳本仍指向早期 `./build/bin/main` 與無 `HLA_DNB_` 前綴的舊 CMake 變數，執行前須留意對齊現行 `hla_dnb` 介面與 `solve` 子指令）。
- `script/plot*.py`：繪製最佳路徑、盤面分數、Stuckboard 剪枝效果與執行緒擴展性圖表。
- `script/hla_dnb_completion.bash`：Shell 自動補全薄層橋接腳本（目標新增）。
