# 00 與 Barker & Korf (2012) 的差距清單與演進路線（Known Gaps & Roadmap）

> **知識 DAG 定位**：演進與決策層
> **前置閱讀**：[01 SD2 殘局定理與鏈分類](../01_domain/01_sd2_and_chains.md)、[02 搜尋演算法與對稱性正規化](../01_domain/02_search_and_symmetry.md)、[01 建置與基準測試](../02_engineering/01_build_and_benchmark.md)
> **延伸導讀**：[01 架構決策日誌（ADR Log）](01_adr_log.md)

---

## 1. 基準對照：Barker & Korf (2012) *Solving Dots-and-Boxes* (AAAI-12)

Barker & Korf (2012) 首次以精確搜尋解出 4×5 點格棋，其求解器核心整合了 **Alpha-Beta、雙界置換表、盤面對稱性、獨立子棋局分解（Board Decomposition）、鏈約化（Chains / Hard-Hearted Handouts）與 Nimstring 理論**。

下表對照現行 `hla_dnb`（以 `core::Position` + `Negamax_tt_sd2` 為主體）與論文技術棧的現況：

| 技術項目 | Barker & Korf (2012) | `hla_dnb` 現行狀態（`Position` 核心） | 備註／差距 |
| :--- | :---: | :---: | :--- |
| 位元棋盤表示與快速位元操作 | 有 | **已實作**（`uint64_t` / `__int128`） | 支援至 7×7，含 `BOX_MASKS` 與 `pop_lsb` |
| Negamax + Alpha-Beta（含連下規則） | 有 | **已實作**（`Negamax_tt` / `Negamax_tt_sd2`） | 目前為全窗口 Negamax，無 PVS / 零窗口 |
| 全盤對稱性正規化（D2/D4）＋角邊剪枝 | 有 | **已實作**（`TT_isomorphic` + `Board_isomorphic`） | 支援矩形 4 對稱、正方形 8 對稱與四角等價 |
| 著法排序（得分 / 安全步 / 送分步） | 有 | **已實作**（`order_move.hpp`） | TT 最佳步 → `deg3` → 內外安全步 → `deg2` |
| 殘局鏈／環精確解析與中盤縮減 | 鏈約化 + 規則評估 | **已實作且更完整**（`Sd2_eval`） | 覆蓋 `STAR` / `hc` / `cc` / `1sc` / `2sc` / `CHAIN` / `LOOP` 全 SD2 閉式解與中盤 `sd2_prune` |
| **獨立子棋局分解與獨立求解** | **有**（核心加速） | **缺口**（僅存於舊版 `Game_state` 原型 `subboard.hpp`） | 尚未移植至 `Position` 與 `Negamax_tt_sd2` |
| **Nimstring / 組合博弈 SG 值加速** | **有**（用於判斷控制權／必勝態） | **缺口**（僅存於舊版 `nimstring.hpp` 原型） | 尚未以 `Position` 介面重建與整合 |
| **雙界置換表（Dual-Bound TT）＋窄窗口搜尋** | **有**（`[lower, upper]` + PVS / MTD） | **缺口**（現行 `TT_out` 為單界 `value + bound`） | 無法在同一槽位同時累積上下界 |
| **子棋局層級同構雜湊（Subboard Canonical Hash）** | **有** | **缺口**（僅有全盤 D2/D4 正規化） | 無法跨不同外部佈局共享等價獨立子局 |
| **多執行緒平行搜尋** | —（延伸方向） | **缺口**（僅存舊版 `tt_par.hpp` 無鎖 XOR TT 原型） | `Negamax_tt_sd2` 目前為單執行緒 |

---

## 2. 優先順序路線圖（Roadmap）

### 階段一：工程基礎與工具鏈整頓（進行中，P0 工程前提）

在動手推進高風險演算法實驗之前，先確保專案結構、註冊機制與驗證工具鏈無技術債：
1. **知識池與排版規範落地**（Step 1）：同步 `.clang-format`、建立 `docs/knowledge/` DAG 文件。
2. **命名與介面統一**（ADR-001 ~ ADR-006）：
   - 全域改名 `dnb_hla` → `hla_dnb`。
   - 建立核心 `AIRegistry`（`hla_dnb::hla_dnb::ai`）取代各子專案硬編碼 AI 清單。
   - 統一各子專案 `void register_cli(CLI::App& app);` 與 `ludii/include/ludii/`、`ludii/test/` 目錄歸位。
   - 修正 `trace_tree`（並全面檢查 `solve`、`validate`、`ludii`）JIT 的 `-S <project_root>` 路徑解耦。
   - 補齊 `--help` 參數範圍／TT RAM 估算與 C++ `_complete` + 薄層 Bash 自動補全。
3. **基準腳本對齊**：更新 `script/run_bench.sh` 與 `script/run_ablation.sh`（目前仍引用舊執行檔 `./build/bin/main` 與無 `HLA_DNB_` 前綴的 CMake 旗標）。

---

### 階段二：搜尋演算法核心差距補齊（對齊並超越 Barker & Korf 2012）

| 優先級 | 項目 | 目標與預期效益 | 驗證方式 |
| :---: | :--- | :--- | :--- |
| **P0** | **雙界置換表（Dual-Bound TT）＋ Aspiration / PVS（零窗口搜尋）** | 將 `TT_out` 擴展為同時儲存 `[lower, upper]`（維持緊密對齊），搭配迭代加深與零窗口驗證，大幅減少大盤面（4×4、4×5）重搜節點數。 | `validate` 與 `Negamax_tt` 雙盲比對 0 差異；`solve --stats Timing_stats` 比較耗時。 |
| **P0** | **獨立子棋局分解（Subboard Decomposition）移植** | 將舊版 `subboard.hpp` 思想移植至 `core::Position`，當盤面分裂為多個無共享空邊的獨立分量且含 `OUT_OF_SCOPE` 時，識別獨立子局並結合 `sd2_prune` 降低狀態空間指數爆炸。 | `validate` 雙盲驗證 + `trace_tree` 觀察節點縮減率。 |
| **P1** | **子棋局層級同構雜湊（Subboard Canonical Hashing）** | 對平移／旋轉／翻轉等價的獨立子棋局正規化並組合雜湊（類似 `tt_global.hpp` 中已註解的 `get_subboard_hash` 構想），突破全盤對稱性限制。 | 單元測試檢驗同構碰撞與 `validate` 精確性驗證。 |
| **P1** | **Nimstring 判定整合（可選殘局剪枝）** | 評估將舊版 `nimstring.hpp`（SG 值）用於零窗口勝負判定（僅關心贏／輸而非精確分差時，例如開局或窄窗口 `[0, 1]` 探測）。 | 針對勝負判定模式與完整搜尋比對正確性。 |
| **P2** | **多執行緒平行搜尋（Lockless XOR TT + Lazy SMP / YBWC）** | 將舊版 `tt_par.hpp` 的無鎖 XOR 簽名驗證（`key ^ packed`）移植至現行 `core::Position` 與 `Negamax_tt_sd2`，釋放多核 CPU 求解 4×5 / 5×5。 | 多執行緒壓力驗證 + `script/plot_thread_scaling.py` 評估擴展比。 |
| **P2** | **進階啟發式著法排序（Killer / History / 雙交偏好）** | 在 `order_move.hpp` 的靜態 `deg3/1/0/2` 基礎上，加入深度相關 Killer Move 與中盤「避免早開長鏈」啟發式排序。 | `solve --stats Monitor_stats` 觀察 `Avg Cutoff Idx` 與 `Eff Branching`。 |

---

## 3. 演進檢核鐵律

任何階段二的新演算法在合併成為預設引擎之前，**必須同時滿足**：
1. 獨立新增演算法類別（嚴禁直接破壞既有 `Negamax_tt` 基準對照組）。
2. 透過 `hla_dnb validate` 在多種棋盤尺寸（如 3×3、3×4、4×4）與高空邊數 $E$ 上通過大規模組合數加權抽樣雙盲比對（0 mismatch）。
3. 透過 `Dummy_stats` / `Timing_stats` 確認牆鐘時間有實質提升，而非僅降低節點數卻拖慢 NPS。
