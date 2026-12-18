# 系統架構與長期開發規格 (`architecture.md`)

本文件為 `hla_dnb` 專案的長期技術參考，記錄核心搜尋架構、可用 AI 類別清單、編譯期巨集／持久化狀態檔規範、Ludii 多版本 JIT 快取機制，以及 CLI 擴充準則。

---

## 1. Master-Worker JIT 生命週期（核心基準／驗證工具）

系統核心採用編譯期特化（Compile-Time Specialization），以釋放編譯器常數摺疊與迴圈展開最佳化：

1. **CLI Intake**：主程式（`build/bin/dnb_hla`）接收外部參數，將棋盤尺寸、AI 類別與 TT 大小封裝為 `Jit_board` 與 `Jit_ai` 結構。
2. **Blocking JIT Dispatch**：`validate`、`solve`、`trace_tree` 等指令會建立暫存目錄 `build_worker_<PID>`，透過 CMake `-D` 參數注入巨集並編譯出特化 Worker。
3. **Worker Execution & Cleanup**：主程式呼叫 Worker 隱藏指令（如 `_internal_validate`）進行高速運算，任務完成後自動清除暫存目錄。

---

## 2. 可用 AI 類別清單與模板規格

### 2.1 現行架構相容 AI（`namespace hla_dnb::ai`）

所有納入 `ludii` Registry 的 AI 類別皆必須：
- 位於 `namespace hla_dnb::ai`
- 採用 `hla_dnb::core::Position` 作為盤面狀態
- 具備統一模板簽章：`template<size_t TT_CAPACITY, typename Tracker>`
- 實作統一搜尋介面：`ai::Search_result get_search_result(const core::Position& root_state, int depth_limit, bool find_all_score = false, bool extract_path = true)`

| AI 類別名稱 | 對應標頭檔 | 預設 `TT_CAPACITY` | 說明 |
| :--- | :--- | :--- | :--- |
| `Negamax_tt_sd2` | `hla_dnb/include/hla_dnb/ai/negamax_tt_sd2.hpp` | `1 << 24` (`16777216`) | 預設搜尋引擎；含 SD2 評估、同構剪枝與置換表 |
| `Negamax_tt` | `hla_dnb/include/hla_dnb/ai/negamax_tt.hpp` | `1 << 24` (`16777216`) | 標準 Negamax + 同構置換表 |
| `Random` | `hla_dnb/include/hla_dnb/ai/random.hpp` | `0`（接受 `size_t` 佔位參數） | 隨機合法步基準 AI（用於對照測試） |

### 2.2 舊版實驗 AI（Legacy，不納入 Registry）

以下檔案仍依賴早期 `Game_state` / `game_logic` 介面，與現行 `hla_dnb::core::Position` 不相容，僅保留作歷史參考，嚴禁納入 `ludii` Registry：
- `negamax.hpp`、`negamax_nott.hpp`、`negamax_noboardisomorphic.hpp`、`negamax_nomoverordering.hpp`、`negamax_nostuckboard.hpp`
- `negamax_tt_stuckboard.hpp`、`negamax_tt_stuckboard_par.hpp`、`negamax_tt_stuckboard_nimstring.hpp`、`negamax_tt_stuckboard_nimstring2.hpp`
- `negamax_tt_subboard_stuckboard_par.hpp`、`negamax_tt_subboard_stuckboard_stuckboard_par.hpp`
- `basic_mcts.hpp`、`ai_adapter.hpp`

---

## 3. 編譯期巨集與持久化狀態檔 (`build_manifest.txt`)

### 3.1 編譯期注入巨集

| 巨集名稱 | 來源 | 預設值 | 用途 |
| :--- | :--- | :--- | :--- |
| `HLA_DNB_BOARD_H` | `hla_dnb/CMakeLists.txt` | `3` | 編譯期棋盤高度 `core::BOARD_H` |
| `HLA_DNB_BOARD_W` | `hla_dnb/CMakeLists.txt` | `3` | 編譯期棋盤寬度 `core::BOARD_W` |
| `HLA_DNB_COMPILED_BOARD_H` | `ludii/CMakeLists.txt` | `${HLA_DNB_BOARD_H}` | `ludii` 模組啟動比對用之已編譯高度 |
| `HLA_DNB_COMPILED_BOARD_W` | `ludii/CMakeLists.txt` | `${HLA_DNB_BOARD_W}` | `ludii` 模組啟動比對用之已編譯寬度 |
| `HLA_DNB_LUDII_AI_CLASS` | `ludii/CMakeLists.txt` | `Negamax_tt_sd2` | 策略 (A) 單一實例化之 AI 類別識別符 |
| `HLA_DNB_LUDII_AI_NAME` | `ludii/CMakeLists.txt` | `"Negamax_tt_sd2"` | 編譯期 AI 名稱字串 |
| `HLA_DNB_LUDII_TT_SIZE` | `ludii/CMakeLists.txt` | `16777216` | `ludii` AI 的置換表容量 |
| `HLA_DNB_BUILD_DIR` | `ludii/CMakeLists.txt` | `"${CMAKE_BINARY_DIR}"` | 當前 CMake 建置根目錄路徑 |
| `PROJECT_ROOT_DIR` | `hla_dnb/CMakeLists.txt` | `"${CMAKE_SOURCE_DIR}"` | 專案原始碼根目錄路徑 |

### 3.2 持久化狀態檔 (`<BUILD_DIR>/build_manifest.txt`)

每次 CMake configure 時自動寫入 `${CMAKE_BINARY_DIR}/build_manifest.txt`（並於快取歸檔時一併複製至 `build/jit/<config_key>/build_manifest.txt`）：

```text
HEIGHT=3
WIDTH=3
AI=Negamax_tt_sd2
TT_SIZE=16777216
```

---

## 4. Ludii 多版本 JIT 快取架構與執行流程

為避免 `A -> B -> A` 切換參數時反覆重編，同時共用單一 CMake 建置區的 Ninja 與 CPM 依賴快取，`dnb_hla ludii` 採用 **「單一建置區編譯 + 多版本快取共存」** 架構：

1. **版本鍵值 (`config_key`)**：`<H>x<W>_<AI>_tt<LOG2>`（例如 `3x3_Negamax_tt_sd2_tt24`、`2x2_Random_tt10`；若 `TT_SIZE == 0` 則為 `tt0`，非 2 的冪則為 `raw<TT_SIZE>`）。
2. **尺寸自動推算**：若未傳入 `-H` 與 `-W`，先臨時連線 `ludii_port` 查詢開局 `legal` 邊數 $E$，依 $E = 2N(N+1)$ 推算正方形盤面 $N \times N$（$N \in [1, 7]$）。非正方形盤面須顯式指定 `-H` 與 `-W`。
3. **快取命中比對**：
   - 若當前執行檔的編譯期常數 `(H, W, AI, TT_SIZE)` 與目標完全一致，直接啟動 AI。
   - 若不一致，檢查 `build/jit/<config_key>/dnb_hla` 是否存在；若存在且可執行，直接 `execv()` 切換至該快取版本（零編譯延遲）。
4. **按需編譯與併發鎖 (`flock`)**：
   - 若快取不存在，先對 `<BUILD_DIR>/.ludii_jit.lock` 取得排他鎖 `LOCK_EX`，防止多開程序同時寫入 `build/`。
   - 呼叫 `cmake -S <PROJECT_ROOT_DIR> -B <BUILD_DIR> -G Ninja` 注入新參數並建置 `dnb_hla`，完成後原子寫入 `build/jit/<config_key>/dnb_hla`。
   - 透過環境變數 `HLA_DNB_LUDII_REEXEC=1` 搭配 `execv()` 原地切換為新執行檔並顯式帶入 `-H`、`-W`、`--ai`、`--ai_tt_size`，嚴格防止無限重編譯迴圈。

---

## 5. 時間限制搜尋與迭代加深包裝器 (`iterative_deepening.hpp`)

為支援限時對弈同時保持搜尋核心簡潔，時間限制與迭代加深（Iterative Deepening）採「外層通用包裝 + 內層最小掛鉤」設計：

1. **外層通用包裝器（[iterative_deepening.hpp](file:///media/hlajungo/D/linux/repo_my/hla_dnb/hla_dnb/include/hla_dnb/ai/iterative_deepening.hpp)）**：
   - 定義 C++20 Concept `Deadline_capable_ai`（要求具備 `set_deadline(steady_clock::time_point)` 與 `clear_deadline()`）。
   - 提供 `search_with_time_limit(engine, root_state, max_depth, time_limit_ms, ...)`：
     - 當 `time_limit_ms <= 0` 或 AI 不支援限時介面（例如 `Random`）時，直接呼叫 `engine.get_search_result(...)`。
     - 當 `time_limit_ms > 0` 時，以 RAII Guard 確保結束時自動清除 deadline，從 `depth = 1` 遞增至 `max_depth`，**僅採納完整搜尋完畢的深度結果**；若觸發 `Timeout_exception`，立即中止並回傳上一完整深度的最佳步（若連 `depth = 1` 皆超時則回退第一個合法步）。
2. **內層最小掛鉤（`Negamax_tt_sd2` / `Negamax_tt`）**：
   - 在 `negamax()` 入口每 **2048 個節點**檢查一次 `std::chrono::steady_clock::now() >= end_time`，超時時設定 `global_stop` 並拋出 `Timeout_exception()`。
   - 透過 C++ stack unwinding 直接跳過所有尚未完成節點的 `Write_TT:` 寫入，確保置換表不受不完整搜尋結果污染。

---

## 6. CLI 擴充規範

1. **參數命名對齊**：所有子指令統一使用 `-H,--height`、`-W,--width`、`--ai`、`--ai_tt_size`（可同時提供 `--tt_size` 別名）。
2. **`ludii` 限時參數 `--time_limit`**：
   - 單位為毫秒（`ms`），型別 `int`（非負整數），**預設值 `5000`**（`0` 代表不限時）。
   - 為純執行期參數，不納入 JIT `config_key`、不觸發重編譯，但會透過 `execv()` 完整轉發至快取執行檔。
3. **新增 AI 至 `ludii`**：
   - 確認新 AI 符合第 2.1 節介面與模板簽章。
   - 於 [ludii_ai_factory.hpp](file:///media/hlajungo/D/linux/repo_my/hla_dnb/ludii/include/ludii_ai_factory.hpp) 引入標頭檔並將名稱加入 `Ludii_ai_registry::supported_ai_names()`。
   - 於 [ludii_entry.cpp](file:///media/hlajungo/D/linux/repo_my/hla_dnb/ludii/source/ludii_entry.cpp) 同步 `--ai` 的 `CLI::IsMember(...)` 清單（或直接引用 `supported_ai_names()`），無需修改 `Ludii_client`、`Ludii_protocol` 或 `Ludii_adapter`。
