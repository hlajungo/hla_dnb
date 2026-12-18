#pragma once
#include "Fixed_vector.hpp" // 引入 Fixed_vector
#include "Game_state.hpp"
#include "Monitor_stats.hpp"
#include "TT_global.hpp"
#include <atomic>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector> // 必須保留，用來配置海量的 TT table 記憶體
// ==========================================
// 靜態除錯開關 (編譯期決定是否啟用吵鬧模式)
// 若要看詳細報告，改為 true 並重新編譯
// ==========================================
#ifndef VERBOSE_TT
#define VERBOSE_TT true
#endif
// ==========================================
// TT_subboard_par 結構與實作
// ==========================================
inline uint64_t pack_tt(const TT_out& out) {
  uint64_t res= 0;
  res|= (static_cast<uint64_t>(static_cast<uint16_t>(out.value)) << 48);
  res|= (static_cast<uint64_t>(static_cast<uint8_t>(out.depth)) << 40);
  res|= (static_cast<uint64_t>(static_cast<uint8_t>(out.bound)) << 32);
  res|= (static_cast<uint64_t>(out.best_move) << 24);
  return res;
}
inline TT_out unpack_tt(uint64_t data) {
  TT_out out;
  out.value= static_cast<int16_t>(data >> 48);
  out.depth= static_cast<int8_t>(data >> 40);
  out.bound= static_cast<Bound>((data >> 32) & 0xFF);
  out.best_move= static_cast<uint8_t>((data >> 24) & 0xFF);
  return out;
}
struct Lockless_Entry {
  std::atomic<uint64_t> key_signature;
  std::atomic<uint64_t> data;
  Lockless_Entry(): key_signature(0), data(0) {}
  Lockless_Entry(const Lockless_Entry& other) {
    key_signature.store(
        other.key_signature.load(std::memory_order_relaxed), std::memory_order_relaxed);
    data.store(other.data.load(std::memory_order_relaxed), std::memory_order_relaxed);
  }
};
struct TT_Bucket_par {
  Lockless_Entry depth_entry;
  Lockless_Entry always_entry;
};
template<typename Tracker= Dummy_stats> class TT_subboard_par {
private:
  std::vector<TT_Bucket_par> table; // 保持使用 std::vector 於 Heap 配置
  size_t mask;
  void lockfree_write(Lockless_Entry& entry, uint64_t key, const TT_out& tt_out) {
    uint64_t packed= pack_tt(tt_out);
    if(entry.data.load(std::memory_order_relaxed) == packed) { return; }
    entry.data.store(packed, std::memory_order_relaxed);
    entry.key_signature.store(key ^ packed, std::memory_order_release);
  }
  bool lockfree_read(const Lockless_Entry& entry, uint64_t expected_key, TT_out& out) {
    uint64_t sig= entry.key_signature.load(std::memory_order_acquire);
    uint64_t packed= entry.data.load(std::memory_order_relaxed);
    if((sig ^ packed) == expected_key) {
      out= unpack_tt(packed);
      return true;
    }
    return false;
  }
public:
  explicit TT_subboard_par(size_t capacity) {
    size_t power_of_two= 1;
    while(power_of_two < capacity) power_of_two<<= 1;
    table.resize(power_of_two);
    mask= power_of_two - 1;
  }
  // 輔助函式，讓 Negamax 知道當前的 Hash 值
  uint64_t get_hash_for_log(
      const Fixed_vector<Subboard_context, MAX_SUBBOARD>& query) const {
    return bit_hash::get_subboard_hash(query);
  }
  // 回復乾淨的 API 介面 (改吃 Fixed_vector)
  bool lookup(const Fixed_vector<Subboard_context, MAX_SUBBOARD>& query, TT_out& tt_out,
      Tracker* current_tracker= nullptr) {
    if(current_tracker) current_tracker->on_tt_lookup();
    // 提醒：請確保 bit_hash::get_subboard_hash 已經支援 Fixed_vector
    uint64_t key= bit_hash::get_subboard_hash(query);
    size_t idx= key & mask;
    const auto& bucket= table[idx];
    bool hit= lockfree_read(bucket.depth_entry, key, tt_out) ||
              lockfree_read(bucket.always_entry, key, tt_out);
    if(hit) {
      if(current_tracker) current_tracker->on_tt_hit();
#if VERBOSE_TT
      std::cout << "  >>> [TT READ HIT] Hash: 0x" << std::hex << std::uppercase << key
                << std::dec << " | Value: " << tt_out.value
                << " | Depth: " << (int)tt_out.depth << " <<<\n";
#endif
      return true;
    }
    if(current_tracker) current_tracker->on_tt_collision();
    return false;
  }
  // 回復乾淨的 API 介面 (改吃 Fixed_vector)
  void insert(
      const Fixed_vector<Subboard_context, MAX_SUBBOARD>& query, const TT_out& tt_out) {
    uint64_t key= bit_hash::get_subboard_hash(query);
    size_t idx= key & mask;
#if VERBOSE_TT
    std::cout << "  <<< [TT WRITE] Hash: 0x" << std::hex << std::uppercase << key
              << std::dec << " | Value: " << tt_out.value
              << " | Bound: " << (int)tt_out.bound << " >>>\n";
#endif
    auto& bucket= table[idx];
    TT_out existing_depth;
    bool has_depth= lockfree_read(bucket.depth_entry, key, existing_depth);
    if(!has_depth || tt_out.depth >= existing_depth.depth) {
      lockfree_write(bucket.depth_entry, key, tt_out);
      return;
    }
    lockfree_write(bucket.always_entry, key, tt_out);
  }
  bool save_to_disk(const std::string& filename) const {
    std::cout << "[Stuckboard TT] Saving TT to " << filename << " ... ";
    std::ofstream out(filename, std::ios::binary);
    if(!out) return false;
    out.write(reinterpret_cast<const char*>(table.data()),
        table.size() * sizeof(TT_Bucket_par));
    out.close();
    std::cout << "Done.\n";
    return true;
  }
  bool load_from_disk(const std::string& filename) {
    std::ifstream in(filename, std::ios::binary | std::ios::ate);
    if(!in) return false;
    std::streamsize expected_size= table.size() * sizeof(TT_Bucket_par);
    if(in.tellg() != expected_size) return false;
    in.seekg(0, std::ios::beg);
    return static_cast<bool>(
        in.read(reinterpret_cast<char*>(table.data()), expected_size));
  }
};
