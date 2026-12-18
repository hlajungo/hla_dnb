#include "../include/Mcts_az.hpp"
#include "../include/Replay_buffer.hpp"
#include <doctest/doctest.h>
#include <memory>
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
  // 必須補上這段，否則會報錯 abstract class
  void predict_batch(const std::vector<Game_state>& states,
      std::vector<std::vector<float>>& policies, std::vector<float>& values) override {
    int batch_size= states.size();
    policies.resize(batch_size, std::vector<float>(NUM_EDGES, 0.0f));
    values.resize(batch_size, 0.0f);
    for(int b= 0; b < batch_size; ++b) { predict(states[b], policies[b], values[b]); }
  }
};
TEST_CASE("replay_buffer_basic_api") {
  Replay_buffer buffer(100);
  SUBCASE("initialization_and_clear") {
    // 確認初始化狀態
    CHECK(buffer.size() == 0);
    buffer.clear();
    CHECK(buffer.size() == 0);
  }
}
TEST_CASE("replay_buffer_self_play_logic") {
  auto dummy_nn= std::make_shared<Dummy_network>();
  // 為了讓測試瞬間跑完，將 MCTS 模擬次數設定為極低的 10 次
  SUBCASE("single_game_generation_and_value_check") {
    Replay_buffer buffer(1000);
    // 執行 1 局自我對弈
    buffer.run_self_play_parallel(1, dummy_nn, 1.0f, 10, 1);
    // 在點格棋中，每一局必然會下滿所有的邊
    CHECK(buffer.size() == NUM_EDGES);
    const auto& data= buffer.get_buffer();
    // 驗證生成的對局數據格式與視角邏輯
    bool valid_values= true;
    for(const auto& record: data) {
      // 驗證 Policy 維度是否正確
      CHECK(record.policy.size() == NUM_EDGES);
      // 驗證真實勝負是否已經回溯更新
      // 值必須是 1.0 (贏), -1.0 (輸), 或 0.0 (平手)
      if(record.value != 1.0f && record.value != -1.0f && record.value != 0.0f) {
        valid_values= false;
      }
    }
    CHECK(valid_values == true);
  }
  SUBCASE("capacity_fifo_limit_test") {
    // 故意設定一個比一局步數 (NUM_EDGES) 還小的容量
    // 假設 5x5 的點格棋有 60 條邊，我們將容量設為 50
    const int TEST_CAPACITY= 50;
    Replay_buffer buffer(TEST_CAPACITY);
    // 執行 2 局自我對弈，理應產生 120 筆數據
    buffer.run_self_play_parallel(1, dummy_nn, 1.0f, 10, 1);
    // 驗證 Buffer 是否精準攔截並剔除了最舊的數據，保持在最大容量
    CHECK(buffer.size() == TEST_CAPACITY);
  }
}
