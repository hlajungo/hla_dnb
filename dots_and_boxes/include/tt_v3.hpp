#pragma once
//#include "config.hpp"
#include "game.hpp"
#include "monitor_stat.hpp"
#include "zobrist_v2.hpp"
#include <vector>
// ==============================================================================
// TT_v3 結構定義
// ==============================================================================
enum class Bound_v3 : int8_t { NO= 0, EXACT= 1, UPPER= 2, LOWER= 3 };
struct TT_out_v3 {
  int16_t value;  // 2 bytes
  int8_t depth;   // 1 byte
  Bound_v3 bound; // 1 byte
  // 總計 4 bytes，完美對齊！
  TT_out_v3(): value(0), depth(-1), bound(Bound_v3::NO) {}
};
struct TT_entry_v3 {
  uint64_t key;     // 8 bytes
  TT_out_v3 tt_out; // 4 bytes
  // 總計 12 bytes。捨棄 is_valid。
  TT_entry_v3(): key(0) {}
};
struct TT_Bucket_v3 {
  TT_entry_v3 depth_entry;
  TT_entry_v3 always_entry;
  // 總計 24 bytes。
  // 以前可能是 48 bytes 甚至更大，現在縮小了一半！
};
//enum class Bound_v3 : char { NO= 0, EXACT= 1, UPPER= 2, LOWER= 3 };
//struct TT_out_v3 {
//TT_out_v3(): bound(Bound_v3::NO), value(0), depth(-1) {}
//Bound_v3 bound;
//int value;
//int depth;
//};
//struct TT_entry_v3 {
//uint64_t key;
//TT_out_v3 tt_out;
//bool is_valid= false; // 標記這個 Slot 是否有資料
//};
//// 每個 Bucket 只有兩個 Slot (Two-Tier 替換策略)
//struct TT_Bucket_v3 {
//TT_entry_v3 depth_entry;  // Slot 1: 深度優先 (只被更深或相等的搜尋覆蓋)
//TT_entry_v3 always_entry; // Slot 2: 最新優先 (永遠覆蓋)
//};
// TT_v3 類別
template<typename Tracker= Dummy_stats> class TT_v3 {
private:
  std::vector<TT_Bucket_v3> table;
  size_t mask; // 用於快速 bitwise 取模
  Tracker* tracker;
public:
  // capacity 必須是 2 的次方 (例如 2^24)，以利使用 bitwise AND 加速
  explicit TT_v3(size_t capacity, Tracker* tracker_ptr= nullptr): tracker(tracker_ptr) {
    // 將 capacity 向上對齊到 2 的次方
    size_t power_of_two= 1;
    while(power_of_two < capacity) power_of_two<<= 1;
    table.resize(power_of_two);
    mask= power_of_two - 1;
  }
  bool lookup(const Game_state& query, TT_out_v3& tt_out) {
    if(tracker) tracker->on_tt_lookup();
    uint64_t key= Zobrist_v2::hash(query);
    // 防呆：如果剛好 hash 出 0，強制改成 1，避免與空槽位衝突
    if(key == 0) key= 1;
    size_t idx= key & mask;
    const auto& bucket= table[idx];
    // 檢查第一個 Slot (Depth Preferred)
    if(bucket.depth_entry.key == key) {
      if(tracker) tracker->on_tt_hit();
      tt_out= bucket.depth_entry.tt_out;
      return true;
    }
    // 檢查第二個 Slot (Always Replace)
    if(bucket.always_entry.key == key) {
      if(tracker) tracker->on_tt_hit();
      tt_out= bucket.always_entry.tt_out;
      return true;
    }
    if(tracker) tracker->on_tt_collision();
    return false;
  }
  //bool lookup(const Game_state& query, TT_out_v3& tt_out) {
  //if(tracker) tracker->on_tt_lookup();
  //// 取得 Hash 值 (沿用你原本的 Zobrist_v2)
  //uint64_t key= Zobrist_v2::hash(query);
  //size_t idx= key & mask; // 極速取模
  //const auto& bucket= table[idx];
  //// 檢查第一個 Slot (Depth Preferred)
  //if(bucket.depth_entry.is_valid && bucket.depth_entry.key == key) {
  //if(tracker) tracker->on_tt_hit();
  //tt_out= bucket.depth_entry.tt_out;
  //return true;
  //}
  //// 檢查第二個 Slot (Always Replace)
  //if(bucket.always_entry.is_valid && bucket.always_entry.key == key) {
  //if(tracker) tracker->on_tt_hit();
  //tt_out= bucket.always_entry.tt_out;
  //return true;
  //}
  //if(tracker) tracker->on_tt_collision();
  //return false;
  //}
  void insert(const Game_state& st, const TT_out_v3& tt_out) {
    uint64_t key= Zobrist_v2::hash(st);
    size_t idx= key & mask;
    auto& bucket= table[idx];
    // 策略 1：如果目前的 depth 更深，覆蓋 depth_entry
    // 或者是空的，也直接填入 depth_entry
    if(tt_out.depth >= bucket.depth_entry.tt_out.depth) {
      bucket.depth_entry.key= key;
      bucket.depth_entry.tt_out= tt_out;
      //bucket.depth_entry.is_valid= true;
      return;
    }
    // 策略 2：否則，一律覆蓋 always_entry (確保最新走訪的節點一定能存下來)
    bucket.always_entry.key= key;
    bucket.always_entry.tt_out= tt_out;
    //bucket.always_entry.is_valid= true;
  }
};
