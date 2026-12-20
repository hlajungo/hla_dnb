# 00 專案總覽（Overview）

> **知識 DAG 定位**：基底層起點（Root Node）
> **前置閱讀**：無
> **延伸導讀**：[01 目錄與命名空間規範](01_directory_and_namespace.md)、[02 程式碼與排版風格](02_code_style.md)、[CLI 與 AI 註冊中心](../02_engineering/00_cli_and_registry.md)

---

## 1. 專案目標

`hla_dnb` 是一個以 **C++20** 開發的高效能 **Dots and Boxes（點格棋）** 精確求解器、演算法驗證平台與外部對弈工具鏈。系統以「編譯期特化（Compile-Time Specialization）＋ 位元棋盤（Bitboard）＋ SD2 殘局拓撲求解」為核心，兼顧演算法研究（搜尋樹視覺化、消融實驗、雙盲隨機驗證）與實戰對弈（Ludii 協定介接與限時迭代加深）。

---

## 2. 單一入口點與四種操作模式

整個專案嚴格維持**單一主執行檔**架構：

- **進入點原始碼**：`source/main.cpp`
- **主執行檔（目標統一命名）**：`build/bin/hla_dnb`（由舊名 `dnb_hla` 全域統一改名，詳見 [ADR-001](../03_decisions/01_adr_log.md#adr-001全域統一目標與執行檔命名為-hla_dnb取代-dnb_hla)）
- **CLI 框架**：CLI11（透過 `cmake/CPM.cmake` 管理），各子專案以統一簽名 `void register_cli(CLI::App& app);` 透過巨集掛載至根 `CLI::App`。

### 支援的四大公開子指令

| 子指令 | 所屬子專案 | 功能說明 |
| :--- | :--- | :--- |
| `validate` | `hla_dnb` | 給定兩隻 AI、棋盤尺寸與最大空邊數 `E`，採組合數加權抽樣（$\binom{N}{E}$）在隨機盤面比對分數，並以 `find_minimal_mismatch` 定位最小差異節點。 |
| `trace_tree` | `hla_dnb` | 給定 AI 與盤面，執行完整搜尋並匯出包含同構遮罩、剪枝狀態與 PV 路徑的搜尋樹 DAG 二進位檔（供 `web_viewer/` 視覺化）。 |
| `solve` | `hla_dnb` | 求解指定盤面，並可選掛載 `Dummy_stats`、`Timing_stats` 或 `Monitor_stats` 輸出效能與搜尋統計報告。 |
| `ludii` | `ludii` | 透過 TCP 連線至 Ludii 本機伺服器，依 UTF-8 協定查詢合法步並以限時迭代加深回傳 `move <index>` 進行對弈。 |

> 另有隱藏的內部子指令（`_internal_validate`、`_internal_trace_tree`、`_internal_solve` 供 JIT Worker 呼叫；`_complete` 供 Shell 自動補全呼叫）。

---

## 3. 子專案清單與依賴關係

根目錄 `CMakeLists.txt` 負責組裝核心與選用子專案，所有子專案皆以 **靜態函式庫（STATIC library）** 形式連結至唯一主執行檔 `hla_dnb`，並透過 `ENABLE_<MODULE>` 巨集實現優雅降級（Graceful Degradation）。

| 子專案目錄 | 靜態庫名稱 | CMake 開關 | 預設值 | 職責說明 |
| :--- | :--- | :--- | :---: | :--- |
| `hla_dnb/` | `hla_dnb` | 無條件載入 | `ON` | 核心引擎：位元棋盤 `Position`、搜尋演算法 `Negamax_tt*`、SD2 評估、對稱置換表、監控統計、核心 CLI 與 `AIRegistry`。 |
| `ludii/` | `ludii` | `BUILD_LUDII` | `ON` | Ludii 外部對弈適配層：TCP Client、UTF-8 協定解析、邊索引雙射、多版本 JIT 快取與 `ludii` 子指令。 |
| `alphazero/` | `alphazero` | `BUILD_ALPHAZERO` | `OFF` | AlphaZero MCTS / ONNX 推論介面與 Python 訓練腳本（選用）。 |
| `board_vision/` | `board_vision` | `BUILD_BOARD_VISION` | `OFF` | OpenCV 棋盤影像辨識模組（選用）。 |
| `server_main/` | `server_main` | `BUILD_SERVER_MAIN` | `OFF` | Replxx 互動終端模組（選用）。 |
| `qt_standalone1/` | `qt_standalone1` | `BUILD_QT_STANDALONE1` | `OFF` | Qt 桌面圖形介面模組（選用）。 |

### 依賴關係圖

```mermaid
flowchart TD
    Main["source/main.cpp -> build/bin/hla_dnb"]
    Core["hla_dnb (核心靜態庫)"]
    Ludii["ludii (Ludii 對弈適配庫)"]
    AZ["alphazero (選用)"]
    BV["board_vision (選用)"]
    CLI11["CLI11 / nlohmann_json / doctest (CPM)"]

    Main --> Core
    Main -.->|ENABLE_LUDII| Ludii
    Main -.->|ENABLE_ALPHAZERO| AZ
    Main -.->|ENABLE_BOARD_VISION| BV
    Ludii --> Core
    AZ --> Core
    Core --> CLI11
```

### 核心保護原則
- **單向依賴**：所有週邊子專案（如 `ludii`、`alphazero`）可依賴 `hla_dnb` 公開介面，但 `hla_dnb` **嚴禁反向依賴**任何週邊子專案（包含標頭檔、原始碼與單元測試）。
- **核心搜尋演算法保護**：週邊模組僅透過統一介面 `get_search_result(...)` 與 `AIRegistry` 存取搜尋核心，不得改動 `hla_dnb/include/hla_dnb/{core,ai,eval,tt}/` 內的既有演算法實作。

---

## 4. 知識庫導讀地圖（Knowledge DAG）

本知識庫採分層 DAG 組織，建議由淺入深閱讀：

```mermaid
flowchart LR
    B0["00_base/00_overview"] --> B1["00_base/01_directory_and_namespace"]
    B0 --> B2["00_base/02_code_style"]
    B0 --> D0["01_domain/00_dnb_rules_and_representation"]
    D0 --> D1["01_domain/01_sd2_and_chains"]
    D0 --> D2["01_domain/02_search_and_symmetry"]
    D1 --> D2
    B1 --> E0["02_engineering/00_cli_and_registry"]
    B2 --> E0
    E0 --> E1["02_engineering/01_build_and_benchmark"]
    D2 --> G0["03_decisions/00_known_gaps_and_roadmap"]
    E1 --> G0
    B1 --> A0["03_decisions/01_adr_log"]
    E0 --> A0
    E1 --> A0
```

- **`00_base/`**：專案全局視角、目錄與命名空間規則、程式碼與 `.clang-format` 風格規範。
- **`01_domain/`**：點格棋規則與位元編碼、SD2 殘局定理與鏈分類、Negamax/TT/對稱性搜尋理論。
- **`02_engineering/`**：CLI11 註冊與 `AIRegistry`、Shell 自動補全、CMake/JIT 建置與零成本統計隔離。
- **`03_decisions/`**：與 Barker & Korf (2012) 的演算法差距清單、演進路線圖與架構決策日誌（ADR-001 至 ADR-006）。
