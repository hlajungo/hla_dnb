#include "../include/Mcts_az.hpp"
#include <Game_state.hpp>
#include <doctest/doctest.h>
// 實作一個簡單的 Dummy_network 用於測試 MCTS 載入模型的邏輯
class Dummy_network: public Neural_network {
public:
  void predict(const Game_state& st, std::vector<float>& policy, float& value) override {
    policy.assign(NUM_EDGES, 0.0f);
    edge_t legal= game_logic::get_legal_moves(st);
    int count= game_logic::get_edge_num(legal);
    if(count > 0) {
      float prob= 1.0f / count;
      edge_t temp_legal= legal;
      while(temp_legal) {
        int idx= game_logic::pop_lsb(temp_legal);
        policy[idx]= prob;
      }
    }
    value= 0.1f;
  }
  void predict_batch(const std::vector<Game_state>& states,
      std::vector<std::vector<float>>& policies, std::vector<float>& values) override {
    int batch_size= states.size();
    policies.resize(batch_size, std::vector<float>(NUM_EDGES, 0.0f));
    values.resize(batch_size, 0.0f);
    for(int b= 0; b < batch_size; ++b) { predict(states[b], policies[b], values[b]); }
  }
};
TEST_CASE("game_logic_basic_test") {
  Game_state st;
  SUBCASE("initial_state_verification") {
    // 初始狀態檢查
    CHECK(st.edges == 0);
    CHECK(st.relative_score == 0);
    CHECK(st.current_player == 0);
    CHECK(game_logic::is_terminal(st) == false);
  }
  SUBCASE("make_move_and_switch_player") {
    // 下出第一步，不應該得分，且必須換手
    int points= game_logic::make_move(st, 0);
    CHECK(points == 0);
    CHECK(st.current_player == 1);
    CHECK(game_logic::test_bit(st.edges, 0) == true);
    CHECK(st.relative_score == 0);
  }
  SUBCASE("complete_a_box_test") {
    // 模擬完成左上角第一個 Box 的情況 (Box index 0)
    // 根據公式，Box 0 的四條邊分別為:
    int top= game_logic::hor_idx(0, 0);
    int bottom= game_logic::hor_idx(1, 0);
    int left= game_logic::ver_idx(0, 0);
    int right= game_logic::ver_idx(0, 1);
    game_logic::make_move(st, top);    // P1 下，未得分，換 P2
    game_logic::make_move(st, bottom); // P2 下，未得分，換 P1
    game_logic::make_move(st, left);   // P1 下，未得分，換 P2
    // 確認換手邏輯正確
    CHECK(st.current_player == 1);
    // P2 下最後一條邊，應得分且不換手
    int points= game_logic::make_move(st, right);
    CHECK(points == 1);
    // P2 得分，故 P1-P2 相對分數應減 1
    CHECK(st.relative_score == -1);
    // 不換手，仍為 P2 (值為 1)
    CHECK(st.current_player == 1);
  }
}
TEST_CASE("mcts_node_computation_test") {
  Game_state dummy_st;
  Mcts_node root(dummy_st, -1, 1.0f, nullptr);
  SUBCASE("puct_score_calculation") {
    // 建立子節點並設置假數據
    root.visit_count= 10;
    auto child= std::make_unique<Mcts_node>(dummy_st, 0, 0.5f, &root);
    child->visit_count= 2;
    child->total_value= 1.0f;
    child->q_value= child->total_value / child->visit_count; // Q = 0.5
    // c_puct = 1.0
    // U = 1.0 * 0.5 * sqrt(10) / (1 + 2) = 0.5 * 3.162 / 3 = 0.527
    // Score = Q + U = 0.5 + 0.527 = 1.027
    float score= child->get_puct_score(1.0f);
    CHECK(score == doctest::Approx(1.027f).epsilon(0.01));
  }
}
TEST_CASE("mcts_az_search_test") {
  Game_state st;
  SUBCASE("neural_network_search") {
    // 測試載入模型的 AlphaZero MCTS
    auto dummy_nn= std::make_shared<Dummy_network>();
    // 先建立佇列 (batch_size 設為 1 即可)
    auto queue= std::make_shared<Inference_queue>(dummy_nn, 1);
    // 傳入佇列、PUCT、模擬次數
    Mcts_az mcts(queue, 1.0f, 50);
    std::vector<float> probs= mcts.search(st);
    CHECK(probs.size() == NUM_EDGES);
    float sum= 0.0f;
    for(float p: probs) { sum+= p; }
    CHECK(sum == doctest::Approx(1.0f));
  }
  SUBCASE("terminal_state_handling") {
    // 測試終局狀態下的 MCTS 處理
    st.edges= game_logic::VALID_EDGES_MASK; // 盤面全滿
    st.relative_score= 5;                   // 設定 P1 贏
    auto dummy_nn= std::make_shared<Dummy_network>();
    // 先建立佇列 (batch_size 設為 1 即可)
    auto queue= std::make_shared<Inference_queue>(dummy_nn, 1);
    // 傳入佇列、PUCT、模擬次數
    Mcts_az mcts(queue, 1.0f, 50);
    std::vector<float> probs= mcts.search(st);
    // 因為已經是終局，根節點沒有子節點，所有機率應為 0
    for(float p: probs) { CHECK(p == 0.0f); }
  }
}
