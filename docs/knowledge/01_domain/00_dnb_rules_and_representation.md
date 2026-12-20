# 00 點格棋規則與位元盤面表示（Rules & Representation）

> **知識 DAG 定位**：領域知識起點
> **前置閱讀**：[00 專案總覽](../00_base/00_overview.md)
> **延伸導讀**：[01 SD2 殘局定理與鏈分類](01_sd2_and_chains.md)、[02 搜尋演算法與對稱性正規化](02_search_and_symmetry.md)

---

## 1. Dots and Boxes 規則摘要

在一個 $H \times W$ 個方格（Box）構成的棋盤上（對應 $(H+1) \times (W+1)$ 個格點）：

1. **總邊數**：
   - 水平邊數：$\text{NUM\_H\_EDGES} = (H + 1) \cdot W$
   - 垂直邊數：$\text{NUM\_V\_EDGES} = H \cdot (W + 1)$
   - 總邊數：$\text{NUM\_EDGES} = 2HW + H + W$
2. **回合與連下規則（Extra Turn）**：
   - 雙方輪流選擇一條尚未落子的空邊填入。
   - 若該步同時完成 1 個或 2 個四邊封閉的方格，落子者獲得對應分數（+1 或 +2）且**強制繼續行棋**（不換手）。
   - 若該步未完成任何方格（得分為 0），則**換手**由對手行棋。
3. **終局與勝負**：
   - 當所有 $\text{NUM\_EDGES}$ 條邊皆填滿時對局結束，總得分高者勝。
   - 因剩餘方格總數固定，本遊戲為**零和（Zero-Sum）**且**剩餘分差無偏（Impartial Remaining Value）**的完全資訊博弈：在任意中間盤面，從當下開始到終局的「當前行棋方淨勝分」僅取決於尚未填入的邊集合，與過去歷史比分及當前是 P1 或 P2 無關。

---

## 2. 編譯期尺寸參數與位元寬度選擇

核心定義位於 `hla_dnb/include/hla_dnb/core/board_config.hpp` 與 `position.hpp`（命名空間 `hla_dnb::core`）：

| 棋盤範圍 | 最大邊數 | `edge_t` 型別 | `relative_score_t` 型別 |
| :--- | :---: | :--- | :--- |
| $H \le 5 \land W \le 5$ | 60 邊（5×5） | `uint64_t`（64-bit） | `int8_t`（最多 25 格） |
| $H \le 7 \land W \le 7$ | 112 邊（7×7） | `unsigned __int128`（128-bit） | `int8_t`（最多 49 格） |

- `BOARD_H`、`BOARD_W` 由編譯期巨集 `HLA_DNB_BOARD_H`、`HLA_DNB_BOARD_W` 注入，讓所有迴圈邊界與查表陣列於編譯期展開。
- `MAX_SUBBOARD` 編譯期常數估算單一盤面最大獨立連通子棋局數量：邊界格數加上內部格數的一半（例如 5×5 時為 $16 + \lfloor 9/2 \rfloor = 20$）。

---

## 3. 位元棋盤（Bitboard）邊索引編碼

`Position::edges` 中第 `idx` 個位元為 `1` 表示該邊已落子，`0` 表示空邊。編號採「**先全部水平邊、後全部垂直邊，皆依列優先（Row-Major）**」排列：

- **水平邊** $H(r, c)$（$0 \le r \le H,\ 0 \le c < W$）：
  $$\text{hor\_idx}(r, c) = r \cdot W + c \in [0,\ \text{NUM\_H\_EDGES} - 1]$$
- **垂直邊** $V(r, c)$（$0 \le r < H,\ 0 \le c \le W$）：
  $$\text{ver\_idx}(r, c) = \text{NUM\_H\_EDGES} + r \cdot (W + 1) + c \in [\text{NUM\_H\_EDGES},\ \text{NUM\_EDGES} - 1]$$
- **方格索引** $B(r, c)$（$0 \le r < H,\ 0 \le c < W$）：
  $$\text{box\_idx}(r, c) = r \cdot W + c \in [0,\ \text{NUM\_BOXES} - 1]$$

### 3×3 棋盤邊索引示意圖（24 條邊，9 個方格）

```text
  .  0  .  1  .  2  .
 12  B 13  B 14  B 15
  .  3  .  4  .  5  .
 16  B 17  B 18  B 19
  .  6  .  7  .  8  .
 20  B 21  B 22  B 23
  .  9  . 10  . 11  .
```

### 編譯期預計算遮罩

| 常數 | 定義與用途 |
| :--- | :--- |
| `VALID_EDGES_MASK` | 低位 `NUM_EDGES` 個位元全為 `1`；合法步即 `(~edges) & VALID_EDGES_MASK`，終局判定即 `edges == VALID_EDGES_MASK`。 |
| `BOX_MASKS[NUM_BOXES]` | 第 `b` 個方格的四條邊（top / bottom / left / right）之位元遮罩；方格已填邊數（Degree）即 `popcount(edges & BOX_MASKS[b])`。 |
| `BOUNDARY_EDGES_MASK` | 棋盤外框四條邊界上的所有邊；`~BOUNDARY_EDGES_MASK` 即為內部邊 `INNER_EDGES_MASK`。 |

---

## 4. `Position` 狀態結構與核心介面

```cpp
struct Position {
  edge_t edges= 0;                   // 已落子位元棋盤
  relative_score_t relative_score= 0;// 累積相對分 (P1 - P2)
  bool current_player= 0;            // 0 = P1, 1 = P2
};
```

### 核心操作與複雜度

| 操作 | 行為說明 |
| :--- | :--- |
| `get_legal_moves()` | $O(1)$ 位元運算回傳所有未填邊遮罩。 |
| `make_move(int edge_idx)` | 設定對應位元，檢查相鄰的 1 或 2 個方格是否封閉，更新 `relative_score`，僅在 `points_gained == 0` 時反轉 `current_player`，回傳該步得分（0、1 或 2）。 |
| `pop_lsb(T& mask)` | 以 `__builtin_ctzll`（支援 64-bit 與 128-bit）於 $O(1)$ 萃取並清除最低位 `1`。 |
| `popcount(edge_t e)` | 以 `std::popcount` 計算位元數（128-bit 拆高低 64-bit 相加）。 |
| `edge_to_box(int edge)` | 回傳該邊相鄰的兩個方格索引 `{box1, box2}`（若位於棋盤外框則其中一側為 `-1`）。 |
| `edge_to_move(int idx)` / `move_to_edge(...)` | 邊索引與 `Move{is_vertical, r, c}` 之間的雙向轉換。 |

---

## 5. 外部輸入與介面編碼對齊

1. **CLI 二進位盤面字串（`--edges`）**：
   - `parse_bin_edges` 採 **LSB 在最右、MSB 在最左**（從字串尾端 `rbegin()` 往 `rend()` 依序對應 `edge_idx = 0, 1, 2, ...`）。
2. **Ludii 邊索引雙射（`Ludii_protocol`）**：
   - 外部 Ludii 伺服器的 `to=<id>` 邊編號與 `hla_dnb` 的列優先編碼不同，統一經由 `ludii_to_local_edge` / `local_edge_to_ludii` 進行雙射轉換（並於 5×5 測試 `test_ludii_5x5.cpp` 驗證全 60 條邊一一對應）。
