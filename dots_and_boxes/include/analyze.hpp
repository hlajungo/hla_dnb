#pragma once
#include "game.hpp"
#include <algorithm>
#include <queue>
#include <vector>
// 定義一個子棋局 (Edges)，包含一組 Box 的 index
using Edges= std::vector<int>;
class Analyze {
public:
  // 輸出結果：不需要搜索的組件 (純鏈/環)
  std::vector<Edges> dont_search;
  // 輸出結果：需要搜索的組件 (複雜結構)
  std::vector<Edges> reco_search;
  // 每個格子的空邊數 (緩存用)
  std::vector<int> box_empty_counts;
  Analyze() { box_empty_counts.resize(NUM_BOXES); }
  // 主函數：傳入當前盤面進行分析
  void run(const Game_state& state) {
    // 1. 重置數據
    dont_search.clear();
    reco_search.clear();
    std::fill(box_empty_counts.begin(), box_empty_counts.end(), 0);
    std::vector<bool> visited(NUM_BOXES, false);
    // 2. 計算每個 Box 的空邊數 (Degree)
    // 同時標記已完成的格子 (Degree=0) 為 visited，排除在圖論分析外
    for(int i= 0; i < NUM_BOXES; ++i) {
      int degree= count_empty_edges(state, i);
      box_empty_counts[i]= degree;
      if(degree == 0) {
        visited[i]= true; // 已經被佔領的格子不參與連通性分析
      }
    }
    // 3. 圖論分解 (找連通分量)
    for(int i= 0; i < NUM_BOXES; ++i) {
      if(visited[i]) continue;
      // 發現一個新的未訪問組件，開始 BFS/DFS
      Edges component;
      bool is_simple_chain= true; // 假設它是簡單鏈/環
      std::queue<int> q;
      q.push(i);
      visited[i]= true;
      while(!q.empty()) {
        int curr_box= q.front();
        q.pop();
        component.push_back(curr_box);
        // 檢查屬性：如果組件中有任何一個格子的空邊數 != 2，
        // 那麼這個組件就不是單純的 Chain/Loop (可能是分叉或開放區域)
        if(box_empty_counts[curr_box] != 2) { is_simple_chain= false; }
        // 尋找鄰居 (通過空邊連接的格子)
        std::vector<int> neighbors= get_connected_neighbors(state, curr_box);
        for(int neighbor: neighbors) {
          if(!visited[neighbor]) {
            visited[neighbor]= true;
            q.push(neighbor);
          }
        }
      }
      // 4. 分類存入
      if(is_simple_chain) {
        dont_search.push_back(component);
      } else {
        reco_search.push_back(component);
      }
    }
  }
private:
  // 輔助：計算某個格子的空邊數
  int count_empty_edges(const Game_state& state, int box_idx) {
    int r= box_idx / BOARD_W;
    int c= box_idx % BOARD_W;
    int count= 0;
    // 上 (Horizontal)
    int h_top= r * BOARD_W + c;
    if(!state.edges[h_top]) count++;
    // 下 (Horizontal)
    int h_bot= (r + 1) * BOARD_W + c;
    if(!state.edges[h_bot]) count++;
    // 左 (Vertical)
    int v_left= NUM_H_EDGES + r * (BOARD_W + 1) + c;
    if(!state.edges[v_left]) count++;
    // 右 (Vertical)
    int v_right= NUM_H_EDGES + r * (BOARD_W + 1) + (c + 1);
    if(!state.edges[v_right]) count++;
    return count;
  }
  // 輔助：獲取與當前格子通過「空邊」相連的鄰居格子
  std::vector<int> get_connected_neighbors(const Game_state& state, int box_idx) {
    std::vector<int> neighbors;
    int r= box_idx / BOARD_W;
    int c= box_idx % BOARD_W;
    // 上鄰居 (r-1, c) -> 檢查 h_top 邊
    int h_top= r * BOARD_W + c;
    if(!state.edges[h_top] && r > 0) { neighbors.push_back(box_idx - BOARD_W); }
    // 下鄰居 (r+1, c) -> 檢查 h_bot 邊
    int h_bot= (r + 1) * BOARD_W + c;
    if(!state.edges[h_bot] && r < BOARD_H - 1) { neighbors.push_back(box_idx + BOARD_W); }
    // 左鄰居 (r, c-1) -> 檢查 v_left 邊
    int v_left= NUM_H_EDGES + r * (BOARD_W + 1) + c;
    if(!state.edges[v_left] && c > 0) { neighbors.push_back(box_idx - 1); }
    // 右鄰居 (r, c+1) -> 檢查 v_right 邊
    int v_right= NUM_H_EDGES + r * (BOARD_W + 1) + (c + 1);
    if(!state.edges[v_right] && c < BOARD_W - 1) { neighbors.push_back(box_idx + 1); }
    return neighbors;
  }
};
