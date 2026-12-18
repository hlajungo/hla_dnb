#pragma once
#include "Onnx_network.hpp"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <future>
#include <mutex>
#include <thread>
#include <vector>
// 推論結果的資料結構
struct Inference_result {
  std::vector<float> policy;
  float value;
};
// 推論請求，將遊戲狀態與異步回傳機制 (promise) 綁定
struct Inference_request {
  Game_state state;
  std::promise<Inference_result> promise;
};
// 推論佇列，負責將多個 MCTS 執行緒的單一推論請求整合成批次 (Batch) 處理
class Inference_queue {
private:
  std::shared_ptr<Neural_network> nn;    // 神經網路模型
  int max_batch_size;                    // 最大批次大小
  std::mutex mtx;                        // 互斥鎖，保護共享佇列
  std::condition_variable cv_queue;      // 條件變數，用於執行緒間的同步
  std::vector<Inference_request*> queue; // 等待推論的請求佇列
  bool stop_flag;                        // 控制背景執行緒停止的標記
  std::thread worker;                    // 背景工作執行緒
  /* Infinite Loop, handling in background
   */
  void process_loop() {
    while(true) {
      std::vector<Inference_request*> batch;
      {
        std::unique_lock<std::mutex> lock(mtx);
        // 等待直到佇列達到最大批次大小，或是超時 50 微秒 (microseconds)
        cv_queue.wait_for(lock, std::chrono::microseconds(50),
            [this]() { return (int)queue.size() >= max_batch_size || stop_flag; });
        // 若收到停止訊號且佇列已清空，則結束執行緒
        if(stop_flag && queue.empty()) return;
        // 決定這次批次要處理的數量
        int take= std::min((int)queue.size(), max_batch_size);
        batch.assign(queue.begin(), queue.begin() + take);
        queue.erase(queue.begin(), queue.begin() + take);
      }
      // 若有收集到請求，則進行神經網路推論
      if(!batch.empty()) {
        std::vector<Game_state> states;
        for(auto req: batch) { states.push_back(req->state); }
        std::vector<std::vector<float>> policies;
        std::vector<float> values;
        // 執行批次預測
        nn->predict_batch(states, policies, values);
        // 將預測結果寫回對應的 promise，喚醒等待中的 MCTS 執行緒
        for(size_t i= 0; i < batch.size(); ++i) {
          Inference_result res{ policies[i], values[i] };
          batch[i]->promise.set_value(res);
        }
      }
    }
  }
public:
  // 建構函式，初始化參數並啟動背景工作執行緒
  Inference_queue(std::shared_ptr<Neural_network> network, int batch_size= 64)
      : nn(network), max_batch_size(batch_size), stop_flag(false) {
    worker= std::thread(&Inference_queue::process_loop, this);
  }
  // 解構函式，確保背景執行緒被正確關閉與回收
  ~Inference_queue() {
    {
      std::lock_guard<std::mutex> lock(mtx);
      stop_flag= true;
    }
    cv_queue.notify_all();
    if(worker.joinable()) { worker.join(); }
  }
  // 接收單一盤面狀態，將其加入佇列並阻塞等待推論結果
  Inference_result push_and_wait(const Game_state& st) {
    Inference_request req;
    req.state= st;
    auto fut= req.promise.get_future();
    {
      std::lock_guard<std::mutex> lock(mtx);
      // 將局部變數的記憶體位置推入佇列 (因後續會立刻阻塞等待，req 記憶體安全)
      queue.push_back(&req);
    }
    cv_queue.notify_one();
    // 阻塞當前執行緒，直到 process_loop 透過 promise 設定結果
    return fut.get();
  }
};
