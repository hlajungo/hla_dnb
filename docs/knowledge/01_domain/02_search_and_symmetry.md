# 02 搜尋演算法、置換表與對稱性正規化（Search & Symmetry）

> **知識 DAG 定位**：領域核心演算法層
> **前置閱讀**：[00 點格棋規則與位元盤面表示](00_dnb_rules_and_representation.md)、[01 SD2 殘局定理與鏈分類](01_sd2_and_chains.md)
> **延伸導讀**：[建置與基準測試](../02_engineering/01_build_and_benchmark.md)、[差距清單與演進路線](../03_decisions/00_known_gaps_and_roadmap.md)

---

## 1. 點格棋特製 Negamax + Alpha-Beta 搜尋

與傳統嚴格交替換手的雙人遊戲不同，點格棋在得分時「不換手」，因此 `Negamax_tt`（`negamax_tt.hpp`）與 `Negamax_tt_sd2`（`negamax_tt_sd2.hpp`）採用**剩餘相對分差視角**的 Negamax 遞迴式：

設 `point_gained = next_state.make_move(move)` 為該步獲得的方格數（0、1 或 2）：

- **得分連下（`point_gained > 0`，不換手）**：
  $$\text{val} = \text{point\_gained} + \text{negamax}(\text{next},\ d - 1,\ \alpha - \text{point\_gained},\ \beta - \text{point\_gained})$$
- **未得分換手（`point_gained == 0`，換對手行棋）**：
  $$\text{val} = -\text{negamax}(\text{next},\ d - 1,\ -\beta,\ -\alpha)$$

### `Negamax_tt_sd2` 單節點執行管線

```mermaid
flowchart TD
    A["進入 negamax(state, depth, alpha, beta)"] --> B{"超時檢查 / 終局 / depth<=0"}
    B -->|命中| R0["回傳 0 或拋出 Timeout_exception"]
    B -->|繼續| C["TT_isomorphic::get_canonical_info(state)<br/>查詢 TT (Impartial Key)"]
    C -->|TT 有效截斷| R1["回傳 TT 值 (EXACT / LOWER / UPPER)"]
    C -->|未截斷| D["Sd2_eval::get_subboards + calculate_final_score"]
    D -->|純 SD2| R2["寫入 EXACT 至 TT，回傳 -sd2_raw_score"]
    D -->|含 OUT_OF_SCOPE| E["Sd2_eval::sd2_prune(state, subboards)<br/>平移窗口 [alpha - pt, beta - pt]"]
    E -->|縮減後變終局或純 SD2| R3["寫入 EXACT 至 TT，回傳 pruned_points - sd2"]
    E -->|需繼續展開| F["Board_isomorphic::filter_moves_detailed"]
    F --> G["依序展開：TT 最佳步 -> deg3 -> deg1_in -> deg1_out -> deg0_in -> deg0_out -> deg2"]
    G --> H["Write_TT：將 total_value 與 forward_map 映射後的 best_move 寫入 TT"]
```

> **重要細節**：若 `sd2_prune` 修改了盤面（`state_modified == true`），原本 `state` 對應的 `tt_best_move` 不適用於縮減後的 `search_state`，因此會跳過 `tt_best_move` 優先嘗試，並在寫回 TT 時將 `best_move` 設為 `255`（無效值）以防污染。

---

## 2. 無偏置換表（Impartial TT）與雙界 TT 概念

### 2.1 為何本專案置換表是「無偏（Impartial）」的？

在 `tt_global.hpp` 中，`bit_hash::get_hash(const Position& st)` **僅雜湊 `st.edges`**，完全不包含 `current_player` 與 `relative_score`：
- 由於 Negamax 計算的是「**從當前盤面出發，當前行棋方還能多贏對手幾分**」，無論目前是 P1 還是 P2 行棋、也不管之前比分多少，只要剩餘空邊集合相同，精確剩餘分差就完全一致。
- 因此不同歷史路徑、甚至先後手對調後抵達的相同邊集合盤面，都能直接共享同一個 TT 條目，大幅提高命中率。

### 2.2 現行置換表記憶體佈局（`tt_global.hpp` / `tt.hpp`）

為最大化 Cache 親和性，結構採緊密對齊設計：

- **`TT_out`（8 Bytes）**：`int16_t value` + `int8_t depth` + `Bound bound`（`NO / EXACT / UPPER / LOWER`）+ `uint8_t best_move` + `padding[3]`。
- **`TT_entry`（16 Bytes）**：`uint64_t key`（SplitMix64 混合後的雜湊鍵；空槽為 `~0ULL`）+ `TT_out`。
- **`TT_Bucket`（32 Bytes）**：**兩槽混合替換策略（Two-Tier Replacement）**：
  1. `depth_entry`（深度優先）：當槽位為空或 `new.depth >= old.depth` 時寫入，保留高價值淺層子樹。
  2. `always_entry`（最新優先）：否則無條件覆蓋，捕捉局部搜尋熱點。
- **容量估算**：容量 `CAPACITY` 須為 2 的冪次，總 RAM 用量為 $\text{CAPACITY} \times 32\text{ Bytes}$：
  - $2^{20} \approx 32\text{ MiB}$
  - $2^{24} \approx 512\text{ MiB}$（預設值）
  - $2^{26} \approx 2\text{ GiB}$

### 2.3 單界 TT vs 雙界 TT（Dual-Bound TT）概念對照

- **現行實作（單界 TT）**：每個 `TT_entry` 僅儲存一組 `(value, bound)`。若同一盤面先以窄窗口獲得 `LOWER = +1`，稍後再以另一窗口獲得 `UPPER = +3`，單一欄位只能覆寫其中一個邊界，遺失另一側資訊。
- **雙界 TT（Dual-Bound TT，如 Barker & Korf 2012 所採用）**：每個條目同時維護 `[lower, upper]` 兩條界線（初始為 $[-\infty, +\infty]$）：
  - 每次 Fail-High 更新 `lower = max(lower, val)`；每次 Fail-Low 更新 `upper = min(upper, val)`；當 `lower == upper` 即自動收斂為 `EXACT`。
  - 搭配 **Zero-Window Search（PVS / MTD(f)）** 或 **Aspiration Window** 時，雙界 TT 能累積跨次重搜的上下界資訊，避免重複探索。此為專案後續核心優化方向之一（見 [差距清單與演進路線](../03_decisions/00_known_gaps_and_roadmap.md)）。

---

## 3. 對稱性正規化與同構步剪枝

本專案在兩個層級利用點格棋的幾何對稱性：

### 3.1 置換表盤面正規化（`TT_isomorphic` / `Symmetry_core`）

`hla_dnb/include/hla_dnb/tt/tt_isomorphic.hpp` 在啟動時預計算所有對稱變換的邊索引映射表：

| 棋盤形狀 | 對稱群 | 變換數量 | 變換清單 |
| :--- | :---: | :---: | :--- |
| 長方形（$W \ne H$） | $D_2$（Klein four-group） | 4 | 恆等、水平翻轉 `hor`、垂直翻轉 `ver`、180° 旋轉 `rot180` |
| 正方形（$W = H$） | $D_4$（二面體群 8 對稱） | 8 | 上述 4 種 + 主對角 `diag`、副對角 `antidiag`、順時針 `rot90`、順時針 `rot270` |

- **Canonical Key 選取**：遍歷群內所有映射，取 `apply_map(st.edges, f_map)` 數值**最小**的位元棋盤作為 `canonical_state`，並同步回傳 `forward_map`（原盤面 → 標準盤面）與 `inverse_map`（標準盤面 → 原盤面；注意 `rot90` 與 `rot270` 互為反函數，其餘映射皆自反）。
- **最佳步座標還原**：寫入 TT 時將 `best_move` 經 `forward_map` 轉為標準座標；查表命中取用 `tt_best_move` 與 `extract_pv` 時，再以 `inverse_map` 還原回當前盤面座標。

### 3.2 著法層級同構過濾（`Board_isomorphic`）

`hla_dnb/include/hla_dnb/eval/board_isomorphic.hpp` 在節點展開前直接剔除等價的冗餘合法步：

1. **四角邊等價剪枝（`corner`）**：若棋盤任一角落的兩條外框邊（一橫一縱）皆為空，則先下其中任一條在對稱上等價（僅差角落格的鏡像翻轉），直接濾除其中一條垂直角邊。
2. **盤面自對稱剪枝（`hor` / `ver` / `diagonal` / `antidiagonal`）**：若當前盤面本身滿足某軸鏡像對稱，則任一對互為鏡像的合法空邊只需保留索引較小者。
3. **分數還原（`restore_scores`）**：當呼叫者以 `find_all_score = true` 要求所有合法步的分數（如 `validate` 或 `trace_tree`）時，搜尋結束後透過不動點疊代將被濾除的對稱步分數自代表步複製回填。

---

## 4. 著法排序（Move Ordering）與限時迭代加深

### 4.1 著法排序策略（`order_move.hpp`）

為了讓 Alpha-Beta 盡早觸發截斷，節點內的著法依以下順序展開：
1. **TT 歷史最佳步（`tt_best_move`）**
2. **`deg3_mask`**：已填 3 邊方格的最後一條邊（立即得分）
3. **`deg1_inner_mask` → `deg1_outer_mask`**：安全步（不製造 3 邊格），優先走內部邊以提早分割出獨立子棋盤
4. **`deg0_inner_mask` → `deg0_outer_mask`**：次安全步，同樣內部優先
5. **`deg2_mask`**：送分步（將 2 邊格變成 3 邊格，留到最後）

（`order_move.hpp` 另提供由棋盤中心向外擴散的預計算螺旋排序 `PRECOMPUTED_SPIRAL` / `get_spiral_order` 供實驗對照。）

### 4.2 限時迭代加深（`iterative_deepening.hpp`）

為支援對弈時限（如 `ludii --time_limit 5000`）並避免置換表被未完成節點污染：
- 外層包裝器 `search_with_time_limit` 以 C++20 Concept `Deadline_capable_ai` 檢查 AI 是否具備 `set_deadline` / `clear_deadline`，並從 `depth = 1` 遞增至 `max_depth`。
- 搜尋內層每 **2048 個節點**輪詢一次 `steady_clock::now() >= end_time`，超時即拋出 `Timeout_exception`，藉由 C++ stack unwinding 直接跳過未完成節點的 `Write_TT:` 寫入。
- 外層**只採納完整結束的最後一個深度**之搜尋結果（若連 `depth = 1` 都超時則安全回退至第一個合法步）。
