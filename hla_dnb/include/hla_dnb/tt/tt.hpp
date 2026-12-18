#pragma once
#include "hla_dnb/core/position.hpp"
#include "hla_dnb/monitor/tt_stats.hpp"
#include "hla_dnb/tt/tt_global.hpp"
#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector>
namespace hla_dnb::tt {
// 導入 CAPACITY 作為編譯期模板參數，配合 std::vector 管理 Heap 記憶體
template<size_t CAPACITY= 1 << 24, typename Tracker= monitor::Dummy_tt_stats> class TT {
private:
  std::vector<TT_Bucket> table_array; // 巨型陣列必須放 Heap
  size_t hash_mask;
  Tracker* monitor_ptr;
public:
  explicit TT(Tracker* tracker_ptr= nullptr): monitor_ptr(tracker_ptr) {
    // 在編譯期驗證容量必須是 2 的次方
    static_assert(
        (CAPACITY & (CAPACITY - 1)) == 0, "TT CAPACITY must be a power of two!");
    hash_mask= CAPACITY - 1;
    // 正確初始化 512MB 陣列
    table_array.resize(CAPACITY);
  }
  bool lookup(const core::Position& query_state, TT_out& out_data,
      Tracker* current_tracker= nullptr) {
    Tracker* active_tracker= current_tracker ? current_tracker : monitor_ptr;
    if(active_tracker) active_tracker->on_tt_lookup();
    uint64_t key= bit_hash::get_hash(query_state);
    size_t idx= key & hash_mask;
    const auto& target_bucket= table_array[idx];
    if(target_bucket.depth_entry.key == key) {
      out_data= target_bucket.depth_entry.tt_out;
      if(active_tracker) active_tracker->on_tt_hit();
      return true;
    }
    if(target_bucket.always_entry.key == key) {
      out_data= target_bucket.always_entry.tt_out;
      if(active_tracker) active_tracker->on_tt_hit();
      return true;
    }
    if(active_tracker) active_tracker->on_tt_collision();
    return false;
  }
  void insert(const core::Position& state, const TT_out& out_data) {
    uint64_t key= bit_hash::get_hash(state);
    size_t idx= key & hash_mask;
    auto& target_bucket= table_array[idx];
    // 槽位為空 (key == ~0ULL) 或新深度大於等於舊深度時，寫入 depth_entry
    if(target_bucket.depth_entry.key == ~0ULL ||
        out_data.depth >= target_bucket.depth_entry.tt_out.depth) {
      target_bucket.depth_entry.key= key;
      target_bucket.depth_entry.tt_out= out_data;
      return;
    }
    // 否則，無條件覆寫 always_entry
    target_bucket.always_entry.key= key;
    target_bucket.always_entry.tt_out= out_data;
  }
  bool save_to_disk(const std::string& filename) const {
    std::cout << "[TT] Saving to " << filename << " ... ";
    std::ofstream out(filename, std::ios::binary);
    if(!out) return false;
    out.write(
        reinterpret_cast<const char*>(table_array.data()), CAPACITY * sizeof(TT_Bucket));
    std::cout << "Done.\n";
    return true;
  }
  bool load_from_disk(const std::string& filename) {
    std::ifstream in(filename, std::ios::binary | std::ios::ate);
    if(!in) return false;
    std::streamsize expected_size= CAPACITY * sizeof(TT_Bucket);
    if(in.tellg() != expected_size) return false;
    in.seekg(0, std::ios::beg);
    return static_cast<bool>(
        in.read(reinterpret_cast<char*>(table_array.data()), expected_size));
  }
};
} // namespace hla_dnb::tt
