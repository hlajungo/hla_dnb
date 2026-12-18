#pragma once
#include "Game_state.hpp"
#include "Inference_queue.hpp"
#include <cmath>
#include <memory>
#include <vector>
// 蒙地卡羅樹搜尋 (MCTS) 的節點結構
class Mcts_node {
public:
  Game_state state;  // 當前節點的遊戲狀態
  int move_id;       // 達到此節點所採取的落子動作 (-1 代表根節點)
  Mcts_node* parent; // 指向父節點的指標
  std::vector<std::unique_ptr<Mcts_node>> children; // 子節點列表
  int visit_count;                                  // 節點被訪問的次數 (N)
  float total_value;                                // 累積的總價值 (W)
  float q_value;                                    // 平均價值 (Q = W / N)
  float prior_prob; // 神經網路輸出的先驗機率 (P)
  bool is_expanded; // 標記該節點是否已經展開過子節點
  Mcts_node(const Game_state& st, int move, float prob, Mcts_node* p)
      : state(st), move_id(move), parent(p), visit_count(0), total_value(0.0f),
        q_value(0.0f), prior_prob(prob), is_expanded(false) {}
  // 判斷是否為葉節點
  bool is_leaf() const { return children.empty(); }
  // 計算並取得 PUCT (Predictor Upper Confidence bound applied to Trees) 分數
  // 用於在樹搜尋過程中平衡探索 (Exploration) 與利用 (Exploitation)
  float get_puct_score(float c_puct) const {
    // 計算探索項 U
    float u_value=
        c_puct * prior_prob * std::sqrt(parent->visit_count) / (1.0f + visit_count);
    // 回傳 Q + U
    return q_value + u_value;
  }
};
// AlphaZero 風格的蒙地卡羅樹搜尋控制器
class Mcts_az {
private:
  std::shared_ptr<Inference_queue> infer_queue; // 共用的推論佇列，負責與神經網路溝通
  float c_puct;                                 // PUCT 公式的探索常數
  int num_simulations;                          // 每次搜尋所需的模擬次數
  std::unique_ptr<Mcts_node> root;              // MCTS 的根節點
public:
  // 建構函式，接收共用的 inference_queue
  Mcts_az(std::shared_ptr<Inference_queue> queue, float puct, int sims)
      : infer_queue(queue), c_puct(puct), num_simulations(sims) {}
  /* get policy from root node by MCTS searching
   */
  std::vector<float> search(Game_state root_state) {
    // 初始化根節點
    root= std::make_unique<Mcts_node>(root_state, -1, 1.0f, nullptr);
    // 若根節點為葉節點，先進行一次推論並展開合法動作
    if(root->is_leaf()) {
      auto res= infer_queue->push_and_wait(root_state);
      expand_node(root.get(), res.policy);
    }
    // 單執行緒走訪，無鎖、無 overhead
    for(int i= 0; i < num_simulations; ++i) {
      std::vector<Mcts_node*> path;
      Game_state state= root_state;
      Mcts_node* node= root.get();
      // 1. 選擇 (Selection)：從根節點往下尋找最佳的葉節點
      while(!node->is_leaf()) {
        node= select_child(node);
        game_logic::make_move(state, node->move_id);
        path.push_back(node);
      }
      // 2. 評估 (Evaluation)：取得神經網路的推論結果
      auto res= infer_queue->push_and_wait(state);
      // 3. 展開 (Expansion)：根據推論的 policy 建立子節點
      if(node->is_leaf()) { expand_node(node, res.policy); }
      // 4. 回溯更新 (Backpropagation)：沿著走訪路徑更新統計數據
      float current_value= -res.value;
      for(int j= path.size() - 1; j >= 0; --j) {
        Mcts_node* p= path[j];
        p->visit_count+= 1;
        p->total_value+= current_value;
        p->q_value= p->total_value / p->visit_count;
        // 根據玩家視角切換，轉換評估值的正負號
        if(p->parent != nullptr &&
            p->parent->state.current_player != p->state.current_player) {
          current_value= -current_value;
        }
      }
      root->visit_count+= 1;
    }
    /* get policy by number of visit of children of root node
     */
    std::vector<float> policy(NUM_EDGES, 0.0f);
    float sum_visits= 0.0f;
    for(const auto& child: root->children) { sum_visits+= child->visit_count; }
    if(sum_visits > 0) {
      for(const auto& child: root->children) {
        policy[child->move_id]= static_cast<float>(child->visit_count) / sum_visits;
      }
    }
    return policy;
  }
private:
  /* Select best child node from node by PUCT
   */
  Mcts_node* select_child(Mcts_node* node) {
    float best_score= -1e9f;
    Mcts_node* best_child= nullptr;
    for(const auto& child: node->children) {
      float score= child->get_puct_score(c_puct);
      if(score > best_score) {
        best_score= score;
        best_child= child.get();
      }
    }
    return best_child;
  }
  /* Select new child node from node by policy
   */
  void expand_node(Mcts_node* node, const std::vector<float>& policy) {
    // 取得當前狀態下所有的合法落子位置 (透過位元運算表示)
    edge_t legal_moves= game_logic::get_legal_moves(node->state);
    while(legal_moves) {
      // 提取最低位的 bit，並轉換為實際的動作索引
      int move_idx= game_logic::pop_lsb(legal_moves);
      Game_state next_state= node->state;
      game_logic::make_move(next_state, move_idx);
      // 建立新的子節點並加入列表中
      node->children.push_back(
          std::make_unique<Mcts_node>(next_state, move_idx, policy[move_idx], node));
    }
    node->is_expanded= true;
  }
};
