# 01 架構決策日誌（ADR Log）

> **知識 DAG 定位**：決策紀錄層
> **前置閱讀**：[01 目錄與命名空間規範](../00_base/01_directory_and_namespace.md)、[00 CLI 架構與 AI 註冊中心](../02_engineering/00_cli_and_registry.md)、[01 建置流程與基準測試](../02_engineering/01_build_and_benchmark.md)
> **延伸導讀**：[00 差距清單與演進路線](00_known_gaps_and_roadmap.md)

本文件以架構決策紀錄（Architecture Decision Record, ADR）格式，記錄本專案重大工程重整決策的背景、結論與影響範圍，供人類開發者與未來 AI 代理理解「為什麼要這樣設計」，避免重蹈覆轍。

---

## ADR-001：全域統一目標與執行檔命名為 `hla_dnb`（取代 `dnb_hla`）

- **狀態**：已決議（Approved，自 Step 1 文件起採用，後續步驟同步修改程式與建置檔）
- **背景**：專案根目錄、CMake `project(hla_dnb)`、核心靜態函式庫 `hla_dnb` 與根命名空間 `hla_dnb::` 皆名為 `hla_dnb`，唯獨主執行檔被命名為反序的 `dnb_hla`（`build/bin/dnb_hla`），造成文件、JIT 調用、快取路徑與使用者認知割裂。
- **決策**：
  - 全域將主執行檔目標名稱、輸出路徑、CLI 顯示名稱、JIT 快取執行檔名（`build/jit/<config_key>/hla_dnb`）、補全腳本與所有文件統一改名為 **`hla_dnb`**。
  - 若需區分靜態庫與執行檔 CMake target，可保留靜態庫為 `hla_dnb_core`（或設定 `OUTPUT_NAME hla_dnb`）使產出執行檔固定位於 `build/bin/hla_dnb`。
- **影響範圍**：根 `CMakeLists.txt`、`source/main.cpp`、所有 JIT 呼叫（`run_*.cpp`、`ludii` JIT）、Shell 補全腳本、所有文件與測試腳本。

---

## ADR-002：統一子專案目錄與命名空間映射規範（含 `ludii` 標頭與測試歸位）

- **狀態**：已決議（Approved）
- **背景**：過去開發 `ludii` 模組時，為求快速而採用扁平目錄 `ludii/include/ludii_*.hpp`、非標準入口 `ludii/source/ludii_entry.cpp`，甚至將 `test_ludii_5x5.cpp` 放置於核心 `hla_dnb/test/` 中，導致命名空間、標頭引入路徑與測試依賴方向發生耦合與分歧。
- **決策**：
  1. 確立「目錄即命名空間」原則：`<根專案>::<子專案>::<目錄>::<函式或物件>`。
  2. 為避免無謂改動既有穩定核心演算法，**既有核心模組暫維持 `hla_dnb::*`**；**新增或重構的 `ai/registry` 與 `cli/*` 使用 `hla_dnb::hla_dnb::*`**；**`ludii` 子專案全面使用 `hla_dnb::ludii::*`**。
  3. 將扁平的 `ludii/include/ludii_*.hpp` 遷入 `ludii/include/ludii/*.hpp`，建立 `ludii/include/ludii/cli/register_cli.hpp` 與 `ludii/source/cli/register_cli.cpp`，並移除 `ludii_entry.{hpp,cpp}`。
  4. 將 `hla_dnb/test/test_ludii_5x5.cpp` 移回 `ludii/test/test_ludii_5x5.cpp`，由 `ludii/CMakeLists.txt` 獨立管理其測試目標，徹底切斷 `hla_dnb` 對 `ludii` 的反向依賴。
- **影響範圍**：`hla_dnb/` 與 `ludii/` 的目錄結構、`#include` 路徑、命名空間宣告與 `CMakeLists.txt` / CTest 設定。

---

## ADR-003：統一 CLI 註冊簽名 `void register_cli(CLI::App& app);` 與宏註冊機制

- **狀態**：已決議（Approved）
- **背景**：先前 `hla_dnb::cli::register_cli(app)` 僅收 `CLI::App&`，而 `hla_dnb::ludii::register_cli(app, argc, argv)` 額外要求傳入 `argc, argv` 供 JIT `execv` 轉發原始命令列，導致 `source/main.cpp` 無法以統一介面或宏註冊各子專案。
- **決策**：
  1. 所有子專案的 CLI 註冊函式統一簽名為：
     ```cpp
     void register_cli(CLI::App& app);
     ```
  2. 每個子專案固定提供 `<subproj>/include/<subproj>/cli/register_cli.hpp` 與 `<subproj>/source/cli/register_cli.cpp`。
  3. `source/main.cpp` 透過統一註冊巨集掛載各子專案；`ludii` JIT 重啟所需之命令列參數改由 `/proc/self/cmdline`（已有 `read_proc_cmdline()` 實作）或已解析選項重建，不再依賴 `main` 傳入 `argc, argv`。
- **影響範圍**：`source/main.cpp`、`hla_dnb/include/hla_dnb/cli/register_cli.hpp`、`ludii/include/ludii/cli/register_cli.hpp` 及其實作檔。

---

## ADR-004：建立核心 `AIRegistry` 消除跨子專案 AI 名稱硬編碼

- **狀態**：已決議（Approved）
- **背景**：目前 `validate`、`solve`、`trace_tree` 各自接受自由字串或部分選項，而 `ludii` 又在 `ludii_ai_factory.hpp` 與 `ludii_entry.cpp` 中各自硬編碼 `{"Negamax_tt_sd2", "Negamax_tt", "Random"}`，造成 `--help` 說明不一致、新增 AI 需改多處，且容易遺漏推薦標註。
- **決策**：
  1. 於核心子專案建立統一的 `AIRegistry`（`hla_dnb/include/hla_dnb/ai/registry.hpp`、`hla_dnb/source/ai/registry.cpp`，命名空間 `hla_dnb::hla_dnb::ai`）。
  2. `AIRegistry` 統一管理所有現行相容 AI 之中繼資料（`name`、`description`、`recommended`、`uses_tt`）與工廠函式，並提供 `all()`、`names()`、`format_help_list()` 等唯讀查詢介面；必須包含 `Negamax_tt_sd2` 並標註推薦。
  3. 嚴禁 `cli`、`ludii` 或其他子專案硬編碼 AI 名稱字串；所有 `--ai`、`--ai1`、`--ai2` 的 `CLI::IsMember(...)` 驗證與 `--help` 說明文字皆須動態取自 `AIRegistry`。
- **影響範圍**：新增 `hla_dnb/include/hla_dnb/ai/registry.hpp` 與 `hla_dnb/source/ai/registry.cpp`；更新 `validate`、`trace_tree`、`solve`、`ludii` 的 CLI 選項定義與 `--help` 說明（含 TT 容量範圍與 RAM 估算）。

---

## ADR-005：解耦式 Shell 自動補全（C++ `_complete` ＋ 薄層 Bash 橋接）

- **狀態**：已決議（Approved）
- **背景**：使用者希望輸入 `./build/bin/hla_dnb vali<Tab>` 或 `--ai Neg<Tab>` 時支援自動補全；若將子指令與選項手寫在 Bash 腳本中，每次新增子專案、選項或 AI 都會發生腳本與 C++ 實作脫節。
- **決策**：
  - 採用 **C++ 動態內省 + 薄層 Bash 橋接** 的折衷解耦方案：
    1. 於主程式實作隱藏子指令 `_complete`，直接遍歷 CLI11 已註冊的 `CLI::App` 樹狀結構（包含各子專案動態掛載的子指令與選項）以及 `AIRegistry` / `CLI::IsMember` 合法值，即時輸出補全候選。
    2. Bash 端僅提供極薄的橋接腳本 `script/hla_dnb_completion.bash`（轉發當前輸入給 `hla_dnb _complete`），並於主程式支援 `--print-completion bash` 方便使用者一鍵載入。
- **影響範圍**：`source/main.cpp`（或共用 CLI 補全模組）、新增 `script/hla_dnb_completion.bash`；各子專案無須額外撰寫任何補全程式碼。

---

## ADR-006：解除 JIT 編譯對呼叫者工作目錄（CWD）的耦合

- **狀態**：已決議（Approved）
- **背景**：從子目錄（例如 `work/`）執行 `../build/bin/hla_dnb trace_tree ...` 時，`run_trace_tree.cpp` 原實作寫死 `cmake -S . -B build_worker_<PID>` 與 `-DCPM_SOURCE_CACHE=.cpm_cache`，導致 CMake 將 `work/` 誤當作原始碼根目錄而因缺少 `CMakeLists.txt` 直接報錯。
- **決策**：
  1. 全面檢視並統一修正 `trace_tree`、`solve`、`validate` 與 `ludii` 的 JIT 編譯路徑定位邏輯。
  2. 一律透過編譯期注入的專案根目錄宏 `PROJECT_ROOT_DIR`（並可輔以 `/proc/self/exe` 備援定位）傳遞 `-S "<project_root>" -B "<build_worker_dir>"` 與 `-DCPM_SOURCE_CACHE="<project_root>/.cpm_cache"`，使 JIT 編譯完全獨立於呼叫者 CWD。
  3. 嚴格保持使用者傳入的相對路徑參數（如 `--out a.txt`、`--log err.log`）仍相對於**原呼叫者工作目錄**生效。
- **影響範圍**：`hla_dnb/source/run/run_trace_tree.cpp`、`run_solve.cpp`、`run_validate.cpp` 及 `ludii` JIT 模組。
