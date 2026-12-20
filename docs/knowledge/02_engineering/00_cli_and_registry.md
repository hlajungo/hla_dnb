# 00 CLI 架構、AI 註冊中心與自動補全（CLI & Registry）

> **知識 DAG 定位**：工程介面層
> **前置閱讀**：[00 專案總覽](../00_base/00_overview.md)、[01 目錄與命名空間規範](../00_base/01_directory_and_namespace.md)、[02 程式碼風格與排版規範](../00_base/02_code_style.md)
> **延伸導讀**：[01 建置流程、JIT 與基準測試](01_build_and_benchmark.md)、[ADR-003 至 ADR-005](../03_decisions/01_adr_log.md)

---

## 1. 單一執行檔與統一 CLI 註冊契約

所有功能皆透過唯一主執行檔 `build/bin/hla_dnb`（由舊名 `dnb_hla` 遷移，見 [ADR-001](../03_decisions/01_adr_log.md#adr-001全域統一目標與執行檔命名為-hla_dnb取代-dnb_hla)）暴露，底層以 **CLI11** 實作。

### 1.1 子專案註冊介面規範

每個需暴露 CLI 子指令的子專案 `<subproj>` 必須嚴格對齊以下檔案位置與函式簽名（見 [ADR-003](../03_decisions/01_adr_log.md#adr-003統一-cli-註冊簽名-void-register_clicliapp-app-與宏註冊機制)）：

- **標頭檔**：`<subproj>/include/<subproj>/cli/register_cli.hpp`
- **實作檔**：`<subproj>/source/cli/register_cli.cpp`
- **統一簽名**：
  ```cpp
  namespace hla_dnb::<subproj>::cli {
  void register_cli(CLI::App& app);
  }
  ```
- **嚴禁傳遞 `argc, argv`**：`register_cli` 僅接收 `CLI::App& app`；若子專案（如 `ludii` JIT 重啟）需要原始參數，應由 CLI11 解析結果重建或讀取 `/proc/self/cmdline`，避免破壞統一簽名。

### 1.2 `source/main.cpp` 巨集註冊與優雅降級

`source/main.cpp` 透過巨集統一掛載已啟用的子專案，未啟用的子專案不會造成連結失敗：

```cpp
// 概念示意（目標架構）
HLA_DNB_REGISTER_MODULE(hla_dnb, app);
#ifdef ENABLE_LUDII
HLA_DNB_REGISTER_MODULE(ludii, app);
#endif
#ifdef ENABLE_ALPHAZERO
HLA_DNB_REGISTER_MODULE(alphazero, app);
#endif
```

其中 `HLA_DNB_REGISTER_MODULE(subproj, app)` 展開為 `hla_dnb::subproj::cli::register_cli(app)`。

---

## 2. 公開子指令與參數對齊規範

| 子指令 | 關鍵參數 | 說明 |
| :--- | :--- | :--- |
| `validate` | `-H,--height`、`-W,--width`、`--ai1`、`--ai1_tt_size`、`--ai2`、`--ai2_tt_size`、`-E,--num_max_empty_edge`、`-n,--num_run`、`--seed`、`--log`、`--tag` | 雙盲隨機抽樣比對兩隻 AI 輸出分數，不一致時自動執行 `find_minimal_mismatch`。 |
| `trace_tree` | `-H,--height`、`-W,--width`、`--ai`、`--tt_size`（別名 `--ai_tt_size`）、`--edges`、`--score`、`--player`、`-o,--out`、`--seed` | 匯出完整搜尋樹 DAG（含同構剪枝遮罩、節點存取狀態與 PV）至二進位檔。 |
| `solve` | `-H,--height`、`-W,--width`、`--ai`、`--stats`、`--tt_size`（別名 `--ai_tt_size`）、`--edges`、`--score`、`--player`、`-o,--out`、`--seed` | 求解單一盤面並依 `--stats` 輸出統計報告。 |
| `ludii` | `<ludii_port>`、`<player_id>`、`[-H,--height]`、`[-W,--width]`、`[--ai]`、`[--ai_tt_size / --tt_size]`、`[--time_limit]` | 連線至 Ludii TCP 伺服器進行實戰對弈；`player_id` 為 `0`（先手）或 `1`（後手），內部自動 +1 轉為 `"player 1"` / `"player 2"`；`--time_limit` 預設 `5000` ms（`0` 表不限時）。 |

### `--help` 說明與範圍標註原則

1. **有限集合參數**：所有具固定選項的參數（如 `--ai`、`--ai1`、`--ai2`、`--stats`）皆須綁定 `CLI::IsMember(...)` 並在 `--help` 中列出合法項目。
2. **數值範圍參數**：如 `-H` / `-W`（支援 $1 \dots 7$）、`player_id`（`0` 或 `1`）、`--time_limit`（$\ge 0$ ms）須標註合法範圍。
3. **TT 容量與 RAM 估算**：所有 TT 參數（`--tt_size`、`--ai_tt_size`、`--ai1_tt_size`、`--ai2_tt_size`）須標註須為 2 的冪次、合法上限與記憶體用量估算（每格 `TT_Bucket = 32 Bytes`，例如 $2^{20} = 32\text{ MiB}$、$2^{24} = 512\text{ MiB}$、$2^{26} = 2\text{ GiB}$）。

---

## 3. 核心 AI 註冊中心（`AIRegistry`）

為消除各子專案（`cli`、`ludii`）重複硬編碼 AI 清單的問題，統一在核心子專案建立單一權威註冊中心（Single Source of Truth，見 [ADR-004](../03_decisions/01_adr_log.md#adr-004建立核心-airegistry-消除跨子專案-ai-名稱硬編碼)）：

- **檔案位置**：
  - `hla_dnb/include/hla_dnb/ai/registry.hpp`
  - `hla_dnb/source/ai/registry.cpp`
- **命名空間**：`hla_dnb::hla_dnb::ai`

### 3.1 中繼資料與查詢介面

每筆已註冊 AI 須提供以下中繼資料與操作介面：

| 介面／欄位 | 型別／簽名 | 用途 |
| :--- | :--- | :--- |
| `name` | `std::string_view` | AI 類別識別名稱（與編譯期模板類別名一致，如 `"Negamax_tt_sd2"`） |
| `description` | `std::string_view` | 簡明功能說明，供 `--help` 顯示 |
| `recommended` | `bool` | 是否標註為預設推薦引擎（`Negamax_tt_sd2` 須設為 `true`） |
| `uses_tt` | `bool` | 是否使用置換表（`Random` 為 `false`，`Negamax_tt*` 為 `true`） |
| `all()` | `std::span<const AIEntry>` | 唯讀遍歷所有註冊項目 |
| `names()` | `std::vector<std::string>` | 取得合法 AI 名稱清單，直接餵給 `CLI::IsMember(...)` 與自動補全 |
| `format_help_list()` | `std::string` | 自動格式化 `--help` 說明文字，並在推薦項目標註 `[Recommended]` |
| `find(name)` / 工廠函式 | 查詢與實例化介面 | 提供執行期檢索與對應建構能力 |

### 3.2 現行納入註冊的相容 AI

僅納入符合 `hla_dnb::core::Position` 與 `template<size_t TT_CAPACITY, typename Tracker>` 規範的正式引擎：

| AI 名稱 | 推薦 | 使用 TT | 對應標頭檔 |
| :--- | :---: | :---: | :--- |
| `Negamax_tt_sd2` | **是** | 是 | `hla_dnb/include/hla_dnb/ai/negamax_tt_sd2.hpp` |
| `Negamax_tt` | 否 | 是 | `hla_dnb/include/hla_dnb/ai/negamax_tt.hpp` |
| `Random` | 否 | 否 | `hla_dnb/include/hla_dnb/ai/random.hpp` |

> **禁止事項**：`validate`、`trace_tree`、`solve`、`ludii` 嚴禁硬編碼上述字串；所有選項檢查與說明文字皆須動態取自 `AIRegistry`。舊版 `Game_state` 系 AI 嚴禁註冊。

---

## 4. 解耦式 Shell 自動補全架構

為使 `./build/bin/hla_dnb vali<Tab>` 或 `--ai Neg<Tab>` 能自動補全，同時避免在 Shell 腳本中重複維護各子專案的子指令與選項清單，採用 **「C++ 內省引擎 + 極薄 Bash 橋接」** 設計（見 [ADR-005](../03_decisions/01_adr_log.md#adr-005解耦式-shell-自動補全c-_complete--薄層-bash-橋接)）：

1. **C++ 隱藏子指令 `_complete`**：
   - 直接遍歷 `CLI::App` 已註冊的子指令樹（自動涵蓋所有已啟用的子專案，包含 `ludii` 等）與各選項的 `CLI::IsMember` / `AIRegistry` 候選值。
   - 自動過濾隱藏指令（`group("")`，如 `_internal_*` 與 `_complete` 本身），依當前命令列前綴輸出候選清單（每行一項）。
2. **極薄 Bash 橋接腳本**：
   - 存放於 `script/hla_dnb_completion.bash`，僅負責將 `COMP_WORDS` / `COMP_CWORD` 轉發給 `hla_dnb _complete` 並填入 `COMPREPLY`。
   - 同時支援 `./build/bin/hla_dnb --print-completion bash` 直接輸出橋接腳本，方便使用者以 `eval "$(./build/bin/hla_dnb --print-completion bash)"` 即時載入。
