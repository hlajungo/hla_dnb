# 01 目錄結構與命名空間規範（Directory & Namespace）

> **知識 DAG 定位**：基底層規範
> **前置閱讀**：[00 專案總覽](00_overview.md)
> **延伸導讀**：[02 程式碼與排版風格](02_code_style.md)、[CLI 與 AI 註冊中心](../02_engineering/00_cli_and_registry.md)、[ADR-002](../03_decisions/01_adr_log.md#adr-002統一子專案目錄與命名空間映射規範含-ludii-標頭與測試歸位)

---

## 1. 目錄即命名空間（Directory-as-Namespace）規則

本專案的命名空間嚴格對應檔案系統層級，標準格式如下：

```text
<根專案名稱>::<子專案名稱>::<目錄>::<...>::<函式或物件>
```

其中 `<根專案名稱>` 固定為 `hla_dnb`。

### 現行核心與新增模組的過渡策略

為避免無意義地擾動既有核心搜尋演算法並維持向後穩定，採用以下明確邊界：

| 範圍 | 檔案路徑範例 | 命名空間 | 狀態 |
| :--- | :--- | :--- | :--- |
| **既有核心模組** | `hla_dnb/include/hla_dnb/{core,ai,eval,tt,monitor,run,trace,jit}/*` | `hla_dnb::{core,ai,eval,tt,...}` | 暫維持既有短寫，不擅自大規模重構 |
| **核心新增／重構模組** | `hla_dnb/include/hla_dnb/ai/registry.hpp`<br>`hla_dnb/include/hla_dnb/cli/register_cli.hpp` | `hla_dnb::hla_dnb::ai`<br>`hla_dnb::hla_dnb::cli` | 嚴格遵循全路徑規則 |
| **`ludii` 子專案** | `ludii/include/ludii/*.hpp`<br>`ludii/include/ludii/cli/register_cli.hpp` | `hla_dnb::ludii`<br>`hla_dnb::ludii::cli` | 嚴格遵循全路徑規則 |
| **其他未來／選用子專案** | `<subproj>/include/<subproj>/cli/register_cli.hpp` | `hla_dnb::<subproj>::cli` | 嚴格遵循全路徑規則 |

---

## 2. 標準子專案目錄佈局

每個子專案 `<subproj>`（如 `hla_dnb`、`ludii`、`alphazero`、`board_vision`）皆須遵循統一結構：

```text
<subproj>/
├── CMakeLists.txt
├── include/
│   └── <subproj>/
│       ├── cli/
│       │   └── register_cli.hpp      # 統一 CLI 註冊介面
│       └── <module>/*.hpp            # 子專案內部公開標頭檔
├── source/
│   ├── cli/
│   │   └── register_cli.cpp          # CLI 註冊實作
│   └── <module>/*.cpp
└── test/
    └── test_<feature>.cpp            # 僅屬於本子專案的單元測試
```

### 關鍵對齊約束

1. **標頭檔隔離前綴**：所有對外或跨檔案引入的標頭檔須置於 `<subproj>/include/<subproj>/` 下，使 `#include "<subproj>/..."` 具備明確來源辨識度，避免不同子專案發生檔名碰撞。
   - 目標結構：`ludii/include/ludii/{adapter,ai_factory,client,jit,protocol}.hpp`（或對應模組名），取代扁平的 `ludii/include/ludii_*.hpp`。
2. **CLI 入口檔名與簽名對齊**：
   - 每個接入主程式的子專案皆須提供：
     - `<subproj>/include/<subproj>/cli/register_cli.hpp`
     - `<subproj>/source/cli/register_cli.cpp`
   - 統一函式簽名：`void register_cli(CLI::App& app);`（**禁止傳入 `argc, argv`**）。
3. **測試歸位原則（Test Ownership）**：
   - 子專案的測試檔必須放在該子專案自己的 `test/` 目錄並由該子專案的 `CMakeLists.txt` 註冊 CTest。
   - 例如 `test_ludii_5x5.cpp` 依賴 `ludii` 協定與核心盤面，目標歸位於 `ludii/test/test_ludii_5x5.cpp`，而非寄放在 `hla_dnb/test/` 中。

---

## 3. 現有核心模組職責分區（`hla_dnb/include/hla_dnb/`）

| 目錄 | 職責 | 現行代表檔案 |
| :--- | :--- | :--- |
| `core/` | 編譯期棋盤常數、位元棋盤 `Position`、固定容量容器 `Fixed_vector`、盤面 I/O | `board_config.hpp`、`position.hpp`、`fixed_vector.hpp`、`position_io.hpp` |
| `ai/` | Header-only 搜尋引擎、搜尋結果與超時例外、迭代加深包裝器、AI 註冊中心 | `negamax_tt_sd2.hpp`、`negamax_tt.hpp`、`random.hpp`、`iterative_deepening.hpp`、`ai_global.hpp`、`registry.hpp`（目標） |
| `eval/` | 盤面評估、SD2 殘局求解與剪枝、同構步過濾、著法排序 | `sd2_eval.hpp`、`board_isomorphic.hpp`、`order_move.hpp` |
| `tt/` | 置換表結構、雜湊函式、D4/D8 盤面正規化 | `tt_global.hpp`、`tt.hpp`、`tt_isomorphic.hpp` |
| `monitor/` | 編譯期注入的零成本／剖析統計器 | `dummy_stats.hpp`、`timing_stats.hpp`、`monitor_stats.hpp`、`trace_tree_stats.hpp` |
| `trace/` | 搜尋樹 DAG 二進位序列化與狀態列舉 | `trace_tree.hpp`、`trace_logger.hpp`、`trace_file.hpp` |
| `jit/` | 執行期轉編譯期的參數載體 | `jit.hpp`（`Jit_board`、`Jit_ai`） |
| `cli/`、`run/` | CLI11 參數綁定與 Master-Worker JIT 執行調度 | `register_cli.hpp`、`validate.hpp`、`solve.hpp`、`trace_tree.hpp`、`run_*.hpp` |

> **Legacy 標記**：`ai/`、`eval/`、`tt/` 下仍存有早期使用 `Game_state` / `game_logic` 介面的實驗檔（如 `stuckboard.hpp`、`subboard.hpp`、`nimstring.hpp`、`tt_par.hpp`、`negamax_tt_stuckboard*.hpp`、`ai_adapter.hpp`）。這些檔案與現行 `hla_dnb::core::Position` 不相容，嚴禁混入現行正式模組或 `AIRegistry`。

---

## 4. 禁止反例（Anti-Patterns）

建立新功能或重構既有程式碼時，**嚴禁**重演以下反例：

| 反例 | 問題點 | 正確作法 |
| :--- | :--- | :--- |
| `ludii/source/ludii_entry.cpp`<br>`ludii/include/ludii_entry.hpp` | 違反統一 CLI 檔名與目錄結構，導致 `source/main.cpp` 出現特例 `#include` 與命名不一致。 | 遷移至 `ludii/include/ludii/cli/register_cli.hpp` 與 `ludii/source/cli/register_cli.cpp`並移除 `ludii_entry.{hpp,cpp}`。 |
| `ludii/include/ludii_*.hpp`（扁平擺放） | 缺少子專案目錄前綴，破壞「目錄即命名空間」原則。 | 遷入 `ludii/include/ludii/*.hpp`，以 `#include "ludii/..."` 引用。 |
| `register_cli(app, argc, argv)` | 與其他子專案簽名不對齊，無法透過統一巨集在 `source/main.cpp` 註冊。 | 統一為 `void register_cli(CLI::App& app);`，需要原始命令列時改由 `/proc/self/cmdline` 或CLI11 參數重建。 |
| `hla_dnb/test/test_ludii_5x5.cpp` | 核心模組反向引入 `ludii` 標頭檔，造成子專案測試耦合。 | 移回 `ludii/test/test_ludii_5x5.cpp`，由 `ludii/CMakeLists.txt` 管理。 |
| 在 `cli/*.cpp` 或 `ludii/` 硬編碼 `{"Negamax_tt_sd2", "Negamax_tt", "Random"}` | 新增 AI 時容易漏改、說明文字與驗證清單不同步。 | 統一由 `hla_dnb::hla_dnb::ai::AIRegistry` 動態查詢。 |
| 在現行 `Position` 模組引入舊版 `Game_state.hpp` 系標頭檔 | 命名空間與型別系統完全不相容，破壞編譯與核心邊界。 | 若需整合舊演算法（如 Subboard / Nimstring），須先以 `core::Position` 完整移植並通過 `validate` 驗證。 |
