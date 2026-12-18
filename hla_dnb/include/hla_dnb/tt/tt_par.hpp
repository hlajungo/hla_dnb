#pragma once
#include "Game_state.hpp"
#include "Monitor_stats.hpp"
#include "TT_global.hpp"
#include <atomic>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector>
// 將 TT_out 壓縮成單一 uint64_t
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
// 真正無鎖的原子節點結構 (16 Bytes)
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
template<typename Tracker= Dummy_stats> class TT_par {
private:
  std::vector<TT_Bucket_par> table;
  size_t mask;
  // 內部封裝的無鎖寫入邏輯
  // 內部封裝的無鎖寫入邏輯
  void lockfree_write(Lockless_Entry& entry, uint64_t key, const TT_out& tt_out) {
    uint64_t packed= pack_tt(tt_out);
    // 【終極效能防護】：如果資料一模一樣，直接 Return！
    // 這一行能把昂貴的「寫入衝突」變成便宜的「讀取操作」，NPS 將會暴增。
    if(entry.data.load(std::memory_order_relaxed) == packed) { return; }
    // 1. 先寫入資料 (Relaxed)
    entry.data.store(packed, std::memory_order_relaxed);
    // 2. 再寫入 Key 與 Data 的 XOR 簽名 (Release)
    entry.key_signature.store(key ^ packed, std::memory_order_release);
  }
  // 內部封裝的無鎖讀取邏輯
  bool lockfree_read(const Lockless_Entry& entry, uint64_t expected_key, TT_out& out) {
    // 1. 先讀取簽名 (Acquire 保證看到最新的資料)
    uint64_t sig= entry.key_signature.load(std::memory_order_acquire);
    // 2. 再讀取資料
    uint64_t packed= entry.data.load(std::memory_order_relaxed);
    // 3. XOR 魔法檢驗：如果讀取過程中發生撕裂，XOR 結果絕對不會等於 key，完美防禦！
    if((sig ^ packed) == expected_key) {
      out= unpack_tt(packed);
      return true;
    }
    return false;
  }
public:
  explicit TT_par(size_t capacity) {
    size_t power_of_two= 1;
    while(power_of_two < capacity) power_of_two<<= 1;
    table.resize(power_of_two);
    mask= power_of_two - 1;
  }
  bool lookup(
      const Game_state& query, TT_out& tt_out, Tracker* current_tracker= nullptr) {
    if(current_tracker) current_tracker->on_tt_lookup();
    uint64_t key= bit_hash::get_hash(query);
    size_t idx= key & mask;
    const auto& bucket= table[idx];
    if(lockfree_read(bucket.depth_entry, key, tt_out)) {
      if(current_tracker) current_tracker->on_tt_hit();
      return true;
    }
    if(lockfree_read(bucket.always_entry, key, tt_out)) {
      if(current_tracker) current_tracker->on_tt_hit();
      return true;
    }
    if(current_tracker) current_tracker->on_tt_collision();
    return false;
  }
  void insert(const Game_state& st, const TT_out& tt_out) {
    uint64_t key= bit_hash::get_hash(st);
    size_t idx= key & mask;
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
    std::cout << "[Disk TT] Saving TT to " << filename << " ... ";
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
