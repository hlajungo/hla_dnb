# 01 SD2 殘局定理與鏈分類（SD2 & Chains）

> **知識 DAG 定位**：領域核心理論（殘局求解與剪枝）
> **前置閱讀**：[00 點格棋規則與位元盤面表示](00_dnb_rules_and_representation.md)
> **延伸導讀**：[02 搜尋演算法與對稱性正規化](02_search_and_symmetry.md)、[差距清單與演進路線](../03_decisions/00_known_gaps_and_roadmap.md)

---

## 1. 對偶圖視角與 SD2 盤面定義

在點格棋中，可將每個**未封閉方格**視為對偶圖（Dual Graph）的頂點，每條**尚未落子的空邊**視為連接相鄰兩方格（或連接方格與棋盤外部邊界）的邊。

- **方格剩餘空邊數（對偶圖度數 $d_{\text{empty}}$）**：對一個未完成方格 $b$，令 $d_{\text{empty}}(b) = \text{popcount}((\sim\text{edges}) \land \text{BOX\_MASKS}[b])$（對應已填邊數 $4 - d_{\text{empty}}$）。
  - $d_{\text{empty}} = 1$：三邊已填（可立即得分的方格），記總數為 $N_1$。
  - $d_{\text{empty}} = 2$：兩邊已填（鏈或環的骨幹方格），記總數為 $N_2$。
  - $d_{\text{empty}} \ge 3$：開局／中盤自由度高的方格（尚未進入純鏈殘局）。
- **SD2 盤面（Sub-Degree-2 / 雙度殘局）**：當整個盤面的每個連通空邊分量皆滿足「要麼為 `STAR`，要麼所有方格僅含 $d_{\text{empty}} \in \{1, 2\}$（即 $N_1 + N_2 = N$）」時，盤面完全由鏈、環與可免費收割的星狀結構組成，稱為 **SD2 盤面**，其精確理論分差可在 $O(\text{edges})$ 時間內直接解析求解，無須展開搜尋樹。

---

## 2. 連通塊萃取與七大拓撲分類（`Sd2_eval`）

`hla_dnb/include/hla_dnb/eval/sd2_eval.hpp` 將殘局分析切分為三層流水線：

1. **Layer 1 — 位元洪水填充（`get_components`）**：在 `get_legal_moves()` 上以位元遮罩展開相鄰方格的空邊，零動態配置切出所有連通分量 `comp_edges`。
2. **Layer 2 — 拓撲特徵萃取（`extract_features`）**：對每個分量計算：
   - $N$：涵蓋的未完成方格總數（`popcount(box_mask)`）
   - $N_1$：$d_{\text{empty}} = 1$ 的方格數（位元遮罩 `deg1_box_mask`）
   - $N_2$：$d_{\text{empty}} = 2$ 的方格數
   - $E_{\text{out}}$：觸碰棋盤外框的空邊數（`popcount(comp_edges & BOUNDARY_EDGES_MASK)`）
   - `is_star`：分量中**每一條空邊**皆至少與一個 $d_{\text{empty}} = 1$ 的方格相鄰。
3. **Layer 3 — 決策樹分類（`classify_components`）**：將分量歸類為 7 種 `BOX_TYPE`：

| `BOX_TYPE` | 判定條件 | 領域定義與戰術意義 |
| :--- | :--- | :--- |
| **`STAR`** | `is_star == true` | **星狀免費區**：所有空邊都直接連著可得分格（例如單格 1-box 免費格、雙格共享空邊，或星狀連吃結構），當前玩家可全數無損收割且不交出控制權（或留作最後一步免費拿分）。 |
| **`OUT_OF_SCOPE`** | `!is_star` 且 $N_1 + N_2 \ne N$ | **超範圍中盤區**：含 $d_{\text{empty}} \ge 3$ 的方格，尚不能直接套用純 SD2 閉式解，但仍可執行部分 `sd2_prune` 縮減。 |
| **`HALF_CLOSED_CHAIN` (`hc`)** | $N_1 + N_2 = N$ 且 $N_1 = 1$ | **半閉鏈（控制鏈）**：一端為可吃格（$d_{\text{empty}}=1$）、另一端開口接至邊界；當前行棋方握有**雙交（Double-Dealing）**選擇權——全吃（得分 $+N$ 並失去主動權）或留 2 格讓對手吃（犧牲 2 格、得分 $N-2$ 但迫使對手先開下一條鏈）。 |
| **`CLOSED_CHAIN` (`cc`)** | $N_1 + N_2 = N$ 且 $N_1 = 2$ | **閉鏈（控制鏈）**：兩端皆為可吃格（通常由環被破開形成，$N \ge 4$）；全吃得 $+N$，雙交（Double-Cross）則留 4 格讓對手吃（得分 $N-4$ 並保住主動權）。 |
| **`SHORT_CHAIN` (`1sc` / `2sc`)** | $N_1 = 0,\ E_{\text{out}} > 0,\ N \in \{1, 2\}$ | **短鏈**：長 1 格記為 `1sc`（數量 $k$）、長 2 格記為 `2sc`（數量 $n$）。開短鏈會直接送給對手 1 或 2 格且無法被對手雙交反制（對 `1sc` 無雙交空間；對 `2sc` 開中央共享邊一次送兩格無雙交空間），主要用來切換先後手奇偶性。 |
| **`CHAIN`** | $N_1 = 0,\ E_{\text{out}} > 0,\ N \ge 3$ | **長鏈（Long Chain）**：長度 $\ge 3$ 的未開啟鏈；誰先被迫打開就必須交出整條鏈（或面臨對手的 2 格雙交）。其中 3-chain（長度 3，數量 $\theta$）在控制值計算中具特殊邊界效應。 |
| **`LOOP`** | $N_1 = 0,\ E_{\text{out}} = 0$ | **閉環（Loop）**：首尾相連的 $d_{\text{empty}}=2$ 封閉迴路，長度必為偶數且 $\ge 4$。被打開時對手可全吃或留 4 格雙交；4-loop（$f$ 個）與 6-loop（$s$ 個）在控制值運算中須單獨處理。 |

---

## 3. SD2 殘局四層疊代收斂定理（`calculate_final_score`）

當盤面不存在 `OUT_OF_SCOPE` 時，`Sd2_eval::calculate_final_score` 依「**純長鏈與環 $G$ → 短鏈 → 控制鏈 (`hc`/`cc`) → 星狀區 (`STAR`)**」四層自底向上收斂出精確值（基於 Berlekamp / Buzzard & Ciere 的 Dots-and-Boxes 控制值理論）：

> **正負號約定（重要）**：`calculate_final_score` 計算的數值 $v_{\text{raw}}$ 在 `Negamax_tt_sd2` 中對應**對手的淨勝分視角**（例如盤面只有 `STAR` 時回傳 `-star_size`），因此在 `Negamax_tt_sd2::negamax` 攔截時會取負號還原為當前行棋方的 Negamax 分數：`exact_score = -sd2_raw_score`。

### Layer 4：純長鏈與環集合 $G$ 的數值 $v(G)$

定義控制值函數：
$$c(G) = \text{size}(G) - 4 \cdot \text{chains}(G) - 8 \cdot \text{loops}(G) + \text{tb}(G)$$
其中尾端修正項（Terminal Bonus）$\text{tb}(G)$ 為：
- $\text{size}(G) = 0 \implies \text{tb} = 0$
- 無長鏈但有環（$\text{chains} = 0,\ \text{loops} \ge 1$）$\implies \text{tb} = 8$
- 有環且所有長鏈皆為 3-chain（$\text{loops} \ge 1,\ \text{chains}_3 = \text{chains} \ge 1$）$\implies \text{tb} = 6$
- 其餘情況 $\implies \text{tb} = 4$

記 $\theta = \text{chains}_3$，依四條規則決定 $v(G)$：
1. **規則 (1)**：若 $c(G) \ge 2$，直接 $v = c(G)$（控制方一路靠雙交取勝）。
2. **規則 (2)**：若 $c(G) = 0$ 且存在 4-loop，且 $G$ **不是**特例 $4\text{-loop} + 3\text{-chain} + 3\text{-chain}$（$\text{size}=10$），則 $v = 0$。
3. **規則 (3)**：若 $\theta = 0$ 或 $(\theta = 1 \land \text{size}(G) \equiv 3 \pmod 4)$：
   - 抽取核心子集 $G_0$（所有 $\ge 8$ 的環、所有 $\ge 4$ 的長鏈；若不存在 $\ge 4$ 長鏈則併入 3-chain），令 $v = c(G_0)$。
   - 依序疊代算子：每個 6-loop 套用 $v \leftarrow |v - 4| + 2$；每個剩餘 3-chain 套用 $v \leftarrow v - 1$；每個 4-loop 套用 $v \leftarrow |v - 4|$。
4. **規則 (4)**：其餘情況由奇偶性決定：$v = (\text{size}(G) \bmod 2 \ne 0)\ ?\ 1 : 2$。

### Layer 3：疊加短鏈（$k$ 個 `1sc`、$n$ 個 `2sc`）
依 $k, n$ 的奇偶性（成對短鏈會互相抵消）：
- $k$ 奇、$n$ 奇：$v \leftarrow v - 1$
- $k$ 奇、$n$ 偶：$v \leftarrow 1 - v$
- $k$ 偶、$n$ 奇：$v \leftarrow 2 - v$
- $k$ 偶、$n$ 偶：$v$ 不變

### Layer 2：疊加控制鏈（`hc` 與 `cc`，總格數 $S_{L2} = \text{hc\_size} + \text{cc\_size}$）
控制鏈賦予行棋方在「全吃」與「雙交保留控制權」間二擇一的能力：
- 若僅有 `cc`（`hc_count == 0 && cc_count > 0`）：$v \leftarrow (v \le 4)\ ?\ (v - S_{L2}) : (8 - v - S_{L2})$
- 若存在 `hc`（`hc_count > 0`）：$v \leftarrow (v \le 2)\ ?\ (v - S_{L2}) : (4 - v - S_{L2})$

### Layer 1：疊加星狀區（`STAR`）
- 最終回傳 $v - \text{star\_size}$。

---

## 4. 中盤部分縮減與著法過濾（`Sd2_eval::sd2_prune`）

即使盤面仍含有 `OUT_OF_SCOPE` 中盤區塊（無法直接終止搜尋），`sd2_prune` 依然能在不改變精確博弈值的前提下提前吃掉必然得分並壓縮分支數：

1. **Step 1（清空 `STAR`）**：無條件直接吃掉所有 `STAR` 分量，累計 `pruned_points`，不改變行棋方。
2. **Step 2（合併多重控制鏈）**：當 `hc + cc > 1` 時，多餘的控制鏈不可能同時用來雙交，優先全吃 `CLOSED_CHAIN`（再吃 `HALF_CLOSED_CHAIN`）直到至多剩 1 條控制鏈。
3. **Step 3（單控制鏈長度壓縮，$A = 1$）**：
   - 若剩餘 1 條 `hc`（長 $N$）：直接吃掉前 $N - 2$ 格，僅保留末端 2 格的關鍵邊與 `oos_edges` 供搜尋在「全吃 vs 雙交」間決策。
   - 若剩餘 1 條 `cc`（長 $N$）：直接吃掉 $N - 4$ 格至剩 4 格閉鏈，選取最小端邊相鄰的 $d_{\text{empty}}=2$ 方格之空邊（對應全吃與留 4 格雙交兩種本質選擇）加上 `oos_edges`。
4. **Step 4（無控制鏈，$A = 0$）**：
   - 若無 `OUT_OF_SCOPE`（純 SD2）：優先只保留 1 條 `1sc` 代表邊；若無 `1sc` 則只保留 1 條 `2sc` 的中央共享邊（避免開外邊送對手雙交空間）。
   - 若存在 `OUT_OF_SCOPE`（或已無短鏈）：因開啟長鏈／環有時可能優於下在 `OUT_OF_SCOPE`，故保留 `oos_edges`、短鏈代表邊，以及**每種不同長度的 `CHAIN` 與 `LOOP` 各 1 條最小索引空邊**（同長度之鏈／環的每一條空邊在拓撲上完全等價）。

> **歷史演進備註**：早期專案在 `eval/stuckboard.hpp` 與 `eval/nimstring.hpp` 中嘗試過 `Stuck_board` 巨集求解與 Nimstring SG 值分析（基於舊版 `Game_state`），現行 `Negamax_tt_sd2` 則改以更精確且涵蓋全 SD2 殘局與中盤部分縮減的 `Sd2_eval` 取代之。
