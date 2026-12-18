#pragma once
#include "Mcts_az.hpp"
#include <Game_state.hpp>
#include <random>
#include <vector>
// 紀錄單步對局資料的結構 (必須保證記憶體連續)
struct Step_record {
  // 將原本的 uint64_t / unsigned __int128 拆分為兩個 64-bit
  // 這是因為 Python/NumPy 原生處理 64-bit int 最有效率
  uint64_t edges_low;
  uint64_t edges_high;
  int relative_score;
  int current_player;
  std::vector<float> policy; // MCTS 算出的機率分布 (長度為 NUM_EDGES)
  float value;               // 真實勝負 [-1.0, 1.0]
};
class Replay_buffer {
private:
  std::vector<Step_record> buffer;
  size_t max_capacity;
  std::mutex buffer_mutex; // 保護寫入 buffer 的鎖
public:
  Replay_buffer(size_t capacity= 100000): max_capacity(capacity) {
    // 預先分配記憶體，避免頻繁 reallocation 降低效能
    buffer.reserve(capacity);
  }
  // 執行自我對弈並產生訓練數據
  void run_self_play_parallel(int num_games, std::shared_ptr<Neural_network> nn,
      float puct, int sims, int threads) {
    // 建立一個供所有遊戲共用的推論佇列
    auto infer_queue= std::make_shared<Inference_queue>(nn, threads);
    std::vector<std::thread> workers;
    std::atomic<int> games_played(0);
    for(int t= 0; t < threads; ++t) {
      workers.emplace_back([&]() {
        // 每個執行緒擁有自己獨立的 MCTS 樹，但共用 infer_queue
        Mcts_az mcts(infer_queue, puct, sims);
        std::mt19937 rng(std::random_device{}());
        while(true) {
          int game_idx= games_played.fetch_add(1);
          if(game_idx >= num_games) break; // 100 局下完就退出
          Game_state state;
          std::vector<Step_record> local_records;
          while(!game_logic::is_terminal(state)) {
            std::vector<float> policy= mcts.search(state);
            // 這裡放你原本的取樣與下子邏輯 (範例為直接取機率最高步)
            int best_move= -1;
            float best_p= -1.0f;
            for(int i= 0; i < NUM_EDGES; ++i) {
              if(policy[i] > best_p) {
                best_p= policy[i];
                best_move= i;
              }
            }
            Step_record rec;
            rec.edges_low= state.edges & 0xFFFFFFFF;
            rec.edges_high= state.edges >> 32;
            rec.relative_score= state.relative_score;
            rec.current_player= state.current_player;
            rec.policy= policy;
            local_records.push_back(rec);
            game_logic::make_move(state, best_move);
          }
          // 終局結算，將 value 寫回 local_records，並推入全域 buffer
          int winner= game_logic::get_winner(state);
          for(auto& rec: local_records) {
            if(winner == 0)
              rec.value= 0.0f;
            else if(winner == (rec.current_player == 0 ? 1 : 2))
              rec.value= 1.0f;
            else
              rec.value= -1.0f;
          }
          std::lock_guard<std::mutex> lock(buffer_mutex);
          for(const auto& rec: local_records) {
            if(buffer.size() >= max_capacity) buffer.erase(buffer.begin());
            buffer.push_back(rec);
          }
        }
      });
    }
    for(auto& w: workers) w.join();
  }
  // 提供給 pybind11 綁定的唯讀存取介面
  const std::vector<Step_record>& get_buffer() const { return buffer; }
  size_t size() const { return buffer.size(); }
  void clear() { buffer.clear(); }
};
