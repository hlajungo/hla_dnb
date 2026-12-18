#pragma once
#include "hla_dnb/trace/trace_file.hpp"
#include "hla_dnb/trace/trace_tree.hpp"
#include <atomic>
#include <condition_variable>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
namespace hla_dnb::trace {
template<typename HeaderT, typename EntryT> class Async_buffer_logger {
protected:
  std::vector<EntryT> buffer_A;
  std::vector<EntryT> buffer_B;
  std::vector<EntryT>* current_buffer;
  std::vector<EntryT>* flush_buffer;
  std::mutex mtx;
  std::condition_variable cv_writer;
  std::condition_variable cv_producer;
  std::thread thread_handle;
  std::atomic<bool> running;
  std::string filepath;
  size_t max_buffer_size;
  void writer_thread() {
    std::vector<EntryT> local_buffer;
    local_buffer.reserve(max_buffer_size);
    std::ofstream out(filepath, std::ios::binary | std::ios::app);
    if(!out) {
      std::cerr << "[FATAL] Logger failed to open file for append!\n";
      return;
    }
    size_t total_flushed= 0;
    while(true) {
      {
        std::unique_lock<std::mutex> lock(mtx);
        cv_writer.wait(lock, [this] {
          return !flush_buffer->empty() || !running.load(std::memory_order_relaxed);
        });
        if(!flush_buffer->empty()) {
          std::swap(local_buffer, *flush_buffer);
          cv_producer.notify_one();
        } else if(!running.load(std::memory_order_relaxed)) {
          break;
        }
      }
      if(!local_buffer.empty()) {
        out.write(reinterpret_cast<const char*>(local_buffer.data()),
            static_cast<std::streamsize>(local_buffer.size() * sizeof(EntryT)));
        out.flush();
        if(out.fail()) {
          std::cerr << "[FATAL] Disk write failed! (Disk full?)\n";
          break;
        }
        total_flushed++;
        if(total_flushed % 10 == 0) {
          std::cout << "[LOGGER] Flushed " << total_flushed * local_buffer.size()
                    << " entries to disk...\n";
        }
        local_buffer.clear();
      }
    }
  }
public:
  Async_buffer_logger(
      const std::string& path, const HeaderT& initial_header, size_t buf_size= 65536)
      : running(true), filepath(path), max_buffer_size(buf_size) {
    current_buffer= &buffer_A;
    flush_buffer= &buffer_B;
    current_buffer->reserve(max_buffer_size);
    flush_buffer->reserve(max_buffer_size);
    std::ofstream out(filepath, std::ios::binary | std::ios::trunc);
    if(out) {
      out.write(reinterpret_cast<const char*>(&initial_header), sizeof(HeaderT));
    }
    thread_handle= std::thread(&Async_buffer_logger::writer_thread, this);
  }
  virtual ~Async_buffer_logger() { stop_and_flush(); }
  void push(const EntryT& entry) {
    std::unique_lock<std::mutex> lock(mtx);
    current_buffer->push_back(entry);
    if(current_buffer->size() >= max_buffer_size) {
      cv_producer.wait(lock, [this] { return flush_buffer->empty(); });
      std::swap(current_buffer, flush_buffer);
      cv_writer.notify_one();
    }
  }
  void stop_and_flush() {
    bool expected= true;
    if(running.compare_exchange_strong(expected, false)) {
      cv_writer.notify_one();
      if(thread_handle.joinable()) thread_handle.join();
      if(!current_buffer->empty()) {
        std::ofstream out(filepath, std::ios::binary | std::ios::app);
        out.write(reinterpret_cast<const char*>(current_buffer->data()),
            static_cast<std::streamsize>(current_buffer->size() * sizeof(EntryT)));
        current_buffer->clear();
      }
    }
  }
  const std::string& get_filepath() const { return filepath; }
};
// 1. 原本的棋盤分數 Logger
class Trace_logger: public Async_buffer_logger<Trace_header, Trace_entry> {
public:
  Trace_logger(const std::string& path, size_t buf_size= 65536);
};
struct Edge_hash {
  size_t operator()(core::edge_t v) const noexcept {
    if constexpr(sizeof(core::edge_t) <= 8) {
      return std::hash<uint64_t>{}(static_cast<uint64_t>(v));
    } else {
      uint64_t lo= static_cast<uint64_t>(v);
      uint64_t hi= static_cast<uint64_t>(v >> 64);
      return static_cast<size_t>(
          std::hash<uint64_t>{}(lo) ^
          (std::hash<uint64_t>{}(hi) + 0x9e3779b97f4a7c15ULL + (lo << 6) + (lo >> 2)));
    }
  }
};
// 2. 搜尋樹完整節點 Logger (支援雙緩衝串流寫入 + 結束時 O(N) 排序與 Header 回填)
class Trace_tree_logger: public Async_buffer_logger<Trace_tree_header, Trace_tree_entry> {
public:
  Trace_tree_logger(const std::string& path, size_t buf_size= 65536);
  void finalize_and_sort(Trace_tree_header& final_header,
      const std::unordered_map<core::edge_t,
          std::vector<std::pair<core::edge_t, Visited_status>>, Edge_hash>& extra_visits,
      const std::vector<core::edge_t>& pv_boards);
};
} // namespace hla_dnb::trace
