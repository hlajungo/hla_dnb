# 02 程式碼風格與排版規範（Code Style）

> **知識 DAG 定位**：基底層規範
> **前置閱讀**：[00 專案總覽](00_overview.md)、[01 目錄與命名空間規範](01_directory_and_namespace.md)
> **延伸導讀**：[CLI 與 AI 註冊中心](../02_engineering/00_cli_and_registry.md)

---

## 1. 既有 `hla_dnb` 命名風格歸納

本節透過檢視 `hla_dnb/include/hla_dnb/` 與 `hla_dnb/source/` 現有程式碼歸納而成，新增與修改程式碼時須與之保持一致：

### 1.1 識別符命名慣例

| 程式元素 | 命名風格 | 既有範例（取自 `hla_dnb` 核心） | 備註 |
| :--- | :--- | :--- | :--- |
| **類別與結構（`class` / `struct`）** | `Pascal_snake_case`（首字大寫，其餘小寫並以底線連接） | `Position`、`Move`、`Fixed_vector`、`Negamax_tt_sd2`、`Sd2_eval`、`Board_isomorphic`、`TT_isomorphic`、`TT_out`、`Monitor_stats`、`Dummy_stats`、`Search_result`、`Canonical_info`、`Jit_board`、`Ordered_moves2` | 縮寫詞（如 `TT`、`SD2`）作首詞時常見 `TT_out`、`Sd2_eval`；新類別建議統一 `Pascal_snake_case`（特殊規格指定名如 `AIRegistry` 依規格書為準）。 |
| **列舉型別（`enum class`）** | `Pascal_snake_case` 或 `UPPER_SNAKE_CASE` | `enum class Bound`、`enum class Visited_status`、`enum class BOX_TYPE` | 新列舉型別建議採 `Pascal_snake_case`；列舉值一律採 `UPPER_SNAKE_CASE`（如 `EXACT`、`UPPER`、`LOWER`、`HALF_CLOSED_CHAIN`）。 |
| **函式與成員方法** | `snake_case` | `get_search_result`、`make_move`、`get_legal_moves`、`pop_lsb`、`get_canonical_info`、`filter_moves_detailed`、`sd2_prune`、`calculate_final_score`、`register_cli`、`run_validate` | 查詢布林值常用 `is_*` / `has_*`；轉換常用 `*_to_*`（如 `edge_to_move`、`edge_to_box`）。 |
| **區域變數與參數** | `snake_case` | `legal_move_mask`、`best_value`、`canonical_info`、`point_gained`、`relative_score`、`current_player` | 避免單字元變數（迴圈索引 `i, r, c, e` 或數學符號 `k, n, v` 除外）。 |
| **類別私有成員** | `snake_case`（`hla_dnb` 核心）或 `snake_case_`（`ludii` 模組） | 核心：`tt_table`、`stats`、`global_stop`、`end_time`<br>`ludii`：`engine_`、`name_`、`factories_` | 在同一類別／檔案內保持一致，勿混用兩種後綴。 |
| **編譯期常數與巨集** | `UPPER_SNAKE_CASE` | `BOARD_H`、`BOARD_W`、`NUM_EDGES`、`NUM_H_EDGES`、`BOX_MASKS`、`VALID_EDGES_MASK`、`BOUNDARY_EDGES_MASK`、`MAX_SUBBOARD`、`INF`、`HLA_DNB_BOARD_H`、`PROJECT_ROOT_DIR` | CMake 注入巨集一律加上 `HLA_DNB_` 前綴（`PROJECT_ROOT_DIR` 為既有例外）。 |
| **型別別名（`using`）** | 基本／領域別名採 `snake_case_t`；特化 AI 別名採 `Pascal_snake_case` | `edge_t`、`relative_score_t`、`Solve_AI_Dummy`、`Trace_Tree_AI`、`Compiled_engine` | — |
| **命名空間** | 全小寫 `snake_case` | `hla_dnb::core`、`hla_dnb::eval`、`hla_dnb::hla_dnb::ai`、`hla_dnb::ludii::cli` | 嚴格對應目錄名稱（見 [01 目錄與命名空間規範](01_directory_and_namespace.md)）。 |
| **檔案與目錄** | 全小寫 `snake_case` | `negamax_tt_sd2.hpp`、`sd2_eval.hpp`、`board_isomorphic.hpp`、`run_trace_tree.cpp`、`register_cli.hpp` | 標頭檔一律 `.hpp`、原始碼一律 `.cpp`；標頭檔保護一律使用 `#pragma once`。 |

### 1.2 核心效能慣用語（Idioms）

- **零動態配置（Hot Path）**：搜尋迴圈與評估層內禁止使用 `std::vector` 動態配置，改用棧上固定容量容器 `core::Fixed_vector<T, MaxCapacity>`。
- **位元板操作**：以 `core::edge_t` 位元遮罩表達合法步與連通塊，搭配 `core::Position::pop_lsb` 與 `core::Position::popcount` 進行硬體級遍歷。
- **編譯期策略注入**：搜尋核心以模板參數 `template<size_t TT_CAPACITY, typename Tracker = monitor::Dummy_stats>` 注入置換表容量與統計器，確保生產執行零虛函式與零分支負擔。
- **編譯期條件裁剪**：對棋盤形狀與位元寬度使用 `if constexpr(core::BOARD_W == core::BOARD_H)` 與 `if constexpr(sizeof(core::edge_t) <= 8)`。

---

## 2. C/C++ 排版規則（`.clang-format`）

專案根目錄 `.clang-format` 已與 `/home/hlajungo/.clang-format/min/.clang-format` 同步，所有新增或修改的 C/C++ 檔案皆須符合此緊湊排版風格：

- **縮排與行寬**：`IndentWidth: 2`、`TabWidth: 2`、`UseTab: Never`、`ColumnLimit: 90`
- **大括號與單行壓縮**：
  - `BreakBeforeBraces: Attach`
  - `AllowShortIfStatementsOnASingleLine: true`
  - `AllowShortLoopsOnASingleLine: true`
  - `AllowShortFunctionsOnASingleLine: All`
  - `AllowShortBlocksOnASingleLine: Always`
  - `AllowShortCaseLabelsOnASingleLine: true`
- **參數、指標與回傳型別**：
  - `PointerAlignment: Left`
  - `BinPackArguments: true`、`BinPackParameters: true`
  - `AlwaysBreakAfterDefinitionReturnType: None`、`AlwaysBreakAfterReturnType: None`、`PenaltyReturnTypeOnItsOwnLine: 600000`
  - `PackConstructorInitializers: BinPack`、`AlignAfterOpenBracket: DontAlign`
- **無多餘空白規則**：
  - `SpaceBeforeAssignmentOperators: false`（例如 `int x= 0;`）
  - `SpaceBeforeCaseColon: false`、`SpaceBeforeCpp11BracedList: false`、`SpaceBeforeCtorInitializerColon: false`、`SpaceBeforeInheritanceColon: false`、`SpaceBeforeJsonColon: false`
  - `SpaceAfterCStyleCast: false`、`SpaceAfterLogicalNot: false`、`SpaceAfterTemplateKeyword: false`
  - `SpaceBeforeRangeBasedForLoopColon: false`、`SpaceBeforeSquareBrackets: false`
  - `SpacesInAngles: Never`、`SpacesInContainerLiterals: false`
  - `SpaceBeforeParens: Custom`（全細項為 `false`，例如 `if(cond)`、`for(int i= 0; ...)`）
  - `SpacesInParens: Custom`（全細項為 `false`）
- **其他**：`Cpp11BracedListStyle: false`、`KeepEmptyLinesAtTheStartOfBlocks: false`、`IndentCaseLabels: false`、`IndentGotoLabels: false`、`ReflowComments: false`

---

## 3. 格式化後處理規則（去空行，重要）

在執行 `clang-format -i` 之後，**必須清除檔案中的所有空白行**，以符合專案高密度閱讀風格：

- **Vim 指令**：
  ```vim
  silent %s/^\s*$\n//ge
  ```
- **Shell 等價指令（批次處理）**：
  ```bash
  clang-format -i <file> && sed -i '/^[[:space:]]*$/d' <file>
  ```

> **注意事項**：
> 1. 請勿對未修改的舊檔案「順手」套用全域格式化，以免產生大量無關 diff。
> 2. 新增檔案或編輯過的檔案在提交前須確認同時執行過 `.clang-format` 與去空行後處理。
