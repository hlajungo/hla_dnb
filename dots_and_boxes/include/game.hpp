#pragma once
#include "config.hpp"
#include "util.hpp"
#include <array>
#include <bitset>
#include <cstdint>
#include <iostream>
#include <nlohmann/json.hpp>
#include <tuple>
using json= nlohmann::json;
#include <vector>
struct Move {
  bool is_vertical;
  int r, c;
  std::string to_str() {
    if(is_vertical) {
      return std::string("V(" + std::to_string(r) + "," + std::to_string(c) + ")");
    } else {
      return std::string("H(" + std::to_string(r) + "," + std::to_string(c) + ")");
    }
  }
};
constexpr int NUM_BOXES= BOARD_W * BOARD_H;
// 橫向邊: (H+1) * W, 縱向邊: H * (W+1)
constexpr int NUM_H_EDGES= (BOARD_H + 1) * BOARD_W;
constexpr int NUM_V_EDGES= BOARD_H * (BOARD_W + 1);
constexpr int NUM_EDGES= NUM_H_EDGES + NUM_V_EDGES;
class Game_state {
public:
  Game_state() {
    edges.reset();
    boxes_captured.reset();
    // 初始化 degrees 為 0
    box_degrees.fill(0);
    scores[0]= 0;
    scores[1]= 0;
    current_player= 0; // P1 start
  }
  /* 2^8=256
   */
  std::bitset<NUM_EDGES> edges;
  std::bitset<NUM_BOXES> boxes_captured;      // 0:未佔領, 1:已佔領
  std::array<uint8_t, NUM_BOXES> box_degrees; // 每個格子"已畫的邊數" (0~4)
  uint8_t scores[2];                          // 分數 (P1: index 0, P2: index 1)
  bool current_player;                        // 當前玩家 (0: P1, 1: P2)
};
//template<int>
class Game_logic {
public:
  //static constexpr int BOARD_H_= BOARD_H;
  //static constexpr int BOARD_W_= BOARD_W;
  static constexpr inline int hor_idx(int r, int c) { return r * BOARD_W + c; }
  static constexpr inline int ver_idx(int r, int c) {
    return NUM_H_EDGES + r * (BOARD_W + 1) + c;
  }
  static constexpr std::array<std::tuple<int, int, int, int>, NUM_BOXES> box2edge= []() {
    std::array<std::tuple<int, int, int, int>, NUM_BOXES> arr{};
    // 從上到下 (Row)
    for(int r= 0; r < BOARD_H; ++r) {
      // 從左到右 (Column)
      for(int c= 0; c < BOARD_W; ++c) {
        // Box 的 1D 索引 (Row-major)
        int idx= r * BOARD_W + c;
        // 水平邊的索引 (Top, Bottom)
        // 每一列有 BOARD_W 個水平邊
        int top= r * BOARD_W + c;
        int bottom= (r + 1) * BOARD_W + c;
        // 垂直邊的索引 (Left, Right)
        // 垂直邊接在所有水平邊 (NUM_H_EDGES) 之後
        // 每一列有 (BOARD_W + 1) 個垂直邊
        int left= NUM_H_EDGES + r * (BOARD_W + 1) + c;
        int right= NUM_H_EDGES + r * (BOARD_W + 1) + (c + 1);
        arr[idx]= { top, bottom, left, right };
      }
    }
    return arr;
  }();
  //static constexpr std::array<std::tuple<int, int, int, int>, NUM_BOXES> box2edge= []() {
  //// 2. 把 lambda 裡面的變數改名為 arr，避免跟外面的 box2edge 撞名 (Variable Shadowing)
  //std::array<std::tuple<int, int, int, int>, NUM_BOXES> arr{};
  //for(int br= 0; br < BOARD_W; ++br) {
  //for(int bc= 0; bc < BOARD_H; ++bc) {
  //int idx= br * BOARD_H + bc;
  //int top= br * BOARD_W + bc;
  //int bottom= (br + 1) * BOARD_W + bc;
  //int left= NUM_H_EDGES + br * (BOARD_W + 1) + bc;
  //int right= NUM_H_EDGES + br * (BOARD_W + 1) + (bc + 1);
  //arr[idx]= { top, bottom, left, right };
  //}
  //}
  //return arr;
  //}();
  //static std::array<std::tuple<int, int, int, int>, NUM_BOXES> box2edge;
  /*
   * 遊戲基本邏輯
   */
  // 取得所有合法步
  static std::vector<int> get_legal_moves(const Game_state& st) {
    std::vector<int> moves;
    moves.reserve(NUM_EDGES - st.edges.count());
    for(int i= 0; i < NUM_EDGES; ++i) {
      if(!st.edges.test(i)) moves.push_back(i);
    }
    return moves;
  }
  static bool is_terminal(const Game_state& st) {
    // 檢查是否所有格子都被佔領
    return st.boxes_captured.all();
  }
  static bool try_make_move(Game_state& st, int edge_idx, bool& is_gained_box) {
    if(st.edges.test(edge_idx)) { return false; }
    is_gained_box= make_move(st, edge_idx);
    return true;
  }
private:
  // For make_move update
  static inline int check_box(Game_state& st, int box_idx) {
    st.box_degrees[box_idx]++;
    if(st.box_degrees[box_idx] == 4) {
      st.boxes_captured.set(box_idx);
      return 1;
    }
    return 0;
  }
public:
  // 執行一步，返回 "是否獲得額外回合"
  static bool make_move(Game_state& st, int edge_idx) {
    // 設定邊
    st.edges.set(edge_idx);
    int points_gained= 0;
    // 邊的編號邏輯: 先橫向 (0 ~ NUM_H_EDGES-1), 再縱向
    if(edge_idx < NUM_H_EDGES) {
      // --- 橫向邊 ---
      int r= edge_idx / BOARD_W;
      int c= edge_idx % BOARD_W;
      // 上方的格子 (r-1, c)
      if(r > 0) { points_gained+= check_box(st, (r - 1) * BOARD_W + c); }
      // 下方的格子 (r, c)
      if(r < BOARD_H) { points_gained+= check_box(st, r * BOARD_W + c); }
    } else {
      // --- 縱向邊 ---
      int v_idx= edge_idx - NUM_H_EDGES;
      int r= v_idx / (BOARD_W + 1);
      int c= v_idx % (BOARD_W + 1);
      // 左邊的格子 (r, c-1)
      if(c > 0) { points_gained+= check_box(st, r * BOARD_W + (c - 1)); }
      // 右邊的格子 (r, c)
      if(c < BOARD_W) { points_gained+= check_box(st, r * BOARD_W + c); }
    }
    st.scores[st.current_player]+= points_gained;
    // 規則：如果得分，保持原玩家回合；否則換人
    if(points_gained == 0) {
      st.current_player= !st.current_player; // toggle 0/1
      return false;
    }
    return true; // 額外回合
  }
  // 獲勝者 (0:平手, 1:P1, 2:P2) -> 注意這裡為了兼容回傳 int
  static int get_winner(const Game_state& st) {
    if(st.scores[0] > st.scores[1]) return 1;
    if(st.scores[1] > st.scores[0]) return 2;
    return 0;
  }
  // --- 輔助函數：追蹤 Double 數量 (LCFL 相關) ---
  // 你的 Negamax heuristic 可以直接呼叫這個，速度極快 (O(N))
  // 計算有多少個格子恰好有 2 條邊被畫 (Potential Chain/Loop components)
  static int count_degree_2_boxes(const Game_state& st) {
    int count= 0;
    for(auto d: st.box_degrees) {
      if(d == 2) count++;
    }
    return count;
  }
  // 轉換 Edge Index 到可讀座標
  static Move edge_to_move(int idx) {
    Move m;
    if(idx < NUM_H_EDGES) {
      m.is_vertical= false;
      m.r= idx / BOARD_W;
      m.c= idx % BOARD_W;
    } else {
      m.is_vertical= true;
      int v= idx - NUM_H_EDGES;
      m.r= v / (BOARD_W + 1);
      m.c= v % (BOARD_W + 1);
    }
    return m;
  }
  static int move_to_edge(const Move& m) { return move_to_edge(m.r, m.c, m.is_vertical); }
  static int move_to_edge(int r, int c, bool is_vertical) {
    if(!is_vertical) {
      // 橫向邊
      // r: 0 ~ BOARD_H
      // c: 0 ~ BOARD_W - 1
      return r * BOARD_W + c;
    } else {
      // 縱向邊
      // Offset 是所有的橫向邊數量
      // r: 0 ~ BOARD_H - 1
      // c: 0 ~ BOARD_W
      return NUM_H_EDGES + r * (BOARD_W + 1) + c;
    }
  }
  // 返回相鄰 edge 的兩個 box 的編號，若不存在該方向的 box 則返回 -1
  // first: Top (for Horz) or Left (for Vert)
  // second: Bottom (for Horz) or Right (for Vert)
  static std::pair<int, int> edge_to_box(int edge) {
    int box1= -1;
    int box2= -1;
    if(edge < NUM_H_EDGES) {
      // --- 橫向邊 ---
      int r= edge / BOARD_W;
      int c= edge % BOARD_W;
      // 上方的格子 (r-1, c)
      if(r > 0) { box1= (r - 1) * BOARD_W + c; }
      // 下方的格子 (r, c)
      if(r < BOARD_H) { box2= r * BOARD_W + c; }
    } else {
      // --- 縱向邊 ---
      int v_idx= edge - NUM_H_EDGES;
      int r= v_idx / (BOARD_W + 1);
      int c= v_idx % (BOARD_W + 1);
      // 左邊的格子 (r, c-1)
      if(c > 0) { box1= r * BOARD_W + (c - 1); }
      // 右邊的格子 (r, c)
      if(c < BOARD_W) { box2= r * BOARD_W + c; }
    }
    return { box1, box2 };
  }
  /* Return Up, Bottom, Left, Right edge of box
   */
  //static std::tuple<int, int, int, int> box_to_edge(int box) {}
  static inline void to_json(const Game_state& st, json& j) {
    j= json{
      // bitset 轉 string ("10100...")
      { "edges", st.edges.to_string() },
      { "boxes_captured", st.boxes_captured.to_string() },
      { "box_degrees", st.box_degrees },            // std::array
      { "scores", { st.scores[0], st.scores[1] } }, // C-array
      { "current_player", st.current_player }       // bool
    };
  }
  static inline void from_json(const json& j, Game_state& st) {
    // string 轉 bitset
    std::string edges_str= j.at("edges").get<std::string>();
    st.edges= std::bitset<NUM_EDGES>(edges_str);
    std::string boxes_str= j.at("boxes_captured").get<std::string>();
    st.boxes_captured= std::bitset<NUM_BOXES>(boxes_str);
    // array 自動轉
    st.box_degrees= j.at("box_degrees").get<std::array<uint8_t, NUM_BOXES>>();
    // list 轉 C-array
    auto s= j.at("scores").get<std::vector<uint8_t>>();
    st.scores[0]= s[0];
    st.scores[1]= s[1];
    st.current_player= j.at("current_player").get<bool>();
  }
  static inline void from_file(const std::string& f, Game_state& st) {
    json j;
    util::file_to_json(f, j);
    Game_logic::from_json(j, st);
  }
  /* 輸出棋盤與分數
   */
  static void print_board(const Game_state& state) {
    std::cout << "\n   ";
    for(int c= 0; c <= BOARD_W; ++c) std::cout << c << "   ";
    std::cout << "\n";
    for(int r= 0; r <= BOARD_H; ++r) {
      // 打印橫向邊 (與點)
      std::cout << r << "  ";
      for(int c= 0; c < BOARD_W; ++c) {
        std::cout << "+";
        int h_idx= r * BOARD_W + c;
        // 使用 bitset 檢查
        if(state.edges.test(h_idx))
          std::cout << "---";
        else
          std::cout << "   ";
      }
      std::cout << "+\n";
      // 打印縱向邊 (與格子內容)
      if(r < BOARD_H) {
        std::cout << "   ";
        for(int c= 0; c <= BOARD_W; ++c) {
          int v_idx= NUM_H_EDGES + r * (BOARD_W + 1) + c;
          // 使用 bitset 檢查
          if(state.edges.test(v_idx))
            std::cout << "|";
          else
            std::cout << " ";
          if(c < BOARD_W) {
            // 這裡改動：因為不再儲存 owner，只檢查是否被佔領
            int box_idx= r * BOARD_W + c;
            if(state.boxes_captured.test(box_idx))
              std::cout << " X "; // 表示已被佔領
            else
              std::cout << "   ";
          }
        }
        std::cout << "\n";
      }
    }
    std::cout << "Score -> P1: " << (int)state.scores[0]
              << " | P2: " << (int)state.scores[1] << "\n";
    std::cout << "Current Player: " << (state.current_player == 0 ? "P1" : "P2") << "\n";
    std::cout << "--------------------------------------\n";
  }
};
//struct Box_edges {
//int top, bottom, left, right;
//};
//// 2. 將 tuple 替換為這個結構體
//constexpr std::array<Box_edges, NUM_BOXES> box2edge= [] {
//std::array<Box_edges, NUM_BOXES> arr{}; // 注意：加上 {} 確保它被初始化
//for(int br= 0; br < BOARD_W; ++br) {
//for(int bc= 0; bc < BOARD_H; ++bc) {
//int idx= br * BOARD_H + bc;
//int top= Game_logic::hor_idx(br, bc);
//int bottom= Game_logic::hor_idx(br + 1, bc);
//int left= Game_logic::ver_idx(br, bc);
//int right= Game_logic::ver_idx(br, bc + 1);
//// C++ 原生結構體的賦值是合法的 constexpr 操作
//arr[idx]= { top, bottom, left, right };
//}
//}
//return arr;
//}();
//constexpr std::array<std::tuple<int, int, int, int>, NUM_BOXES> box2edge= []() {
//std::array<std::tuple<int, int, int, int>, NUM_BOXES> box2edge;
//for(int br= 0; br < BOARD_W; ++br) {
//for(int bc= 0; bc < BOARD_H; ++bc) {
//int idx= br * BOARD_H + bc;
//int top= Game_logic::hor_idx(br, bc);
//int bottom= Game_logic::hor_idx(br + 1, bc);
//int left= Game_logic::ver_idx(br, bc);
//int right= Game_logic::ver_idx(br, bc + 1);
//box2edge[idx]= { top, bottom, left, right };
//}
//}
//return box2edge;
//}();
