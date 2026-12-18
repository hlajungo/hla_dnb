#pragma once
#include "../Game_state.hpp"
#include "ai_global.hpp"
#include <atomic>
#include <condition_variable>
#include <fstream>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <vector>
// 1. 強制取消記憶體對齊，確保二進制文件極致壓縮
class Async_logger {
private:
  std::queue<std::vector<Binary_record>> batch_queue;
  std::mutex queue_mutex;
  std::condition_variable queue_cv;
  std::thread worker_thread;
  std::atomic<bool> is_running{ true };
  std::string output_file;
  void write_loop() {
    // 2. 採用 binary 模式開啟，避免字元轉換干擾
    std::ofstream out(output_file, std::ios::binary | std::ios::trunc);
    if(!out.is_open()) return;
    while(true) {
      std::vector<Binary_record> current_batch;
      {
        std::unique_lock<std::mutex> lock(queue_mutex);
        queue_cv.wait(
            lock, [this] { return !batch_queue.empty() || !is_running.load(); });
        if(batch_queue.empty() && !is_running.load()) { break; }
        current_batch= std::move(batch_queue.front());
        batch_queue.pop();
      }
      // 3. 利用連續記憶體特性，直接將整個陣列區塊寫入硬碟
      if(!current_batch.empty()) {
        out.write(reinterpret_cast<const char*>(current_batch.data()),
            current_batch.size() * sizeof(Binary_record));
      }
    }
    out.close();
  }
  void post_process_file() {
    std::cout << "[Logger] Sorting and deduplicating records...\n";
    // 1. 一次性讀取整份文件
    std::ifstream in(output_file, std::ios::binary | std::ios::ate);
    if(!in.is_open()) return;
    std::streamsize file_size= in.tellg();
    in.seekg(0, std::ios::beg);
    size_t record_count= file_size / sizeof(Binary_record);
    std::vector<Binary_record> all_records(record_count);
    if(!in.read(reinterpret_cast<char*>(all_records.data()), file_size)) {
      std::cerr << "[Logger] Failed to read file for post-processing.\n";
      return;
    }
    in.close();
    if(all_records.empty()) return;
    // 2. 進行排序。優先比較 edge_mask；若相同，保留深度較深的；若深度也相同，EXACT(0) 優先。
    std::sort(all_records.begin(), all_records.end(),
        [](const Binary_record& a, const Binary_record& b) {
          if(a.edge_mask != b.edge_mask) return a.edge_mask < b.edge_mask;
          if(a.depth != b.depth) return a.depth > b.depth;
          return a.bound_type < b.bound_type;
        });
    // 3. 線性去重
    std::vector<Binary_record> unique_records;
    unique_records.reserve(record_count); // 預先分配以避免動態擴容
    unique_records.push_back(all_records[0]);
    for(size_t i= 1; i < all_records.size(); ++i) {
      if(all_records[i].edge_mask != unique_records.back().edge_mask) {
        unique_records.push_back(all_records[i]);
      }
    }
    // 4. 將去重後的結果覆寫回原檔案
    std::ofstream out(output_file, std::ios::binary | std::ios::trunc);
    if(out.is_open()) {
      out.write(reinterpret_cast<const char*>(unique_records.data()),
          unique_records.size() * sizeof(Binary_record));
      out.close();
    }
    std::cout << "[Logger] Deduplication complete. Unique nodes: "
              << unique_records.size() << " / Total written: " << record_count << "\n";
  }
public:
  Async_logger(const std::string& file_path): output_file(file_path) {
    worker_thread= std::thread(&Async_logger::write_loop, this);
  }
  ~Async_logger() { stop(); }
  void push_batch(std::vector<Binary_record>& batch_data) {
    if(batch_data.empty()) return;
    {
      std::lock_guard<std::mutex> lock(queue_mutex);
      batch_queue.push(std::move(batch_data));
    }
    queue_cv.notify_one();
  }
  void stop() {
    if(is_running.load()) {
      is_running.store(false);
      queue_cv.notify_all();
      if(worker_thread.joinable()) { worker_thread.join(); }
      post_process_file();
    }
  }
};
