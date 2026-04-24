#pragma once
#include "config.hpp"
#include "game.hpp"
#include <algorithm>
#include <iostream>
#include <list>
#include <random>
#include <unordered_map>
#include <vector>
#pragma once
#include "game.hpp"
#include <random>
/*
 */
class Zobrist {
private:
  // 1. 將 init_hash 改為 static
  static void init_hash() {
    std::mt19937_64 rng(seed);
    for(int i= 0; i < NUM_EDGES; ++i) {
      do { edge_hash[i]= rng(); } while(edge_hash[i] == 0);
    }
    for(int i= 0; i < NUM_BOXES; ++i) {
      do { box_hash[i]= rng(); } while(box_hash[i] == 0);
    }
    do { side_hash= rng(); } while(side_hash == 0);
  }
  // 2. 利用 C++17 特性，宣告一個 inline static 變數，並用 Lambda 立即執行它
  // 這保證了 init_hash() 會在 main() 函數開始前，僅被執行「唯一一次」
  inline static const bool is_initialized= []() {
    init_hash();
    return true;
  }();
public:
  // 3. 刪除建構子！(HPC 精神：這個類別不該被實例化)
  Zobrist()= delete;
  static uint64_t hash(const Game_state& st) {
    uint64_t hash= 0;
    for(size_t idx= st.edges._Find_first(); idx < NUM_EDGES;
        idx= st.edges._Find_next(idx)) {
      hash^= edge_hash[idx];
    }
    for(size_t idx= st.boxes_captured._Find_first(); idx < NUM_BOXES;
        idx= st.boxes_captured._Find_next(idx)) {
      hash^= box_hash[idx];
    }
    if(st.current_player == 0) hash^= side_hash;
    return hash;
  }
private:
  constexpr static int seed= SEED; // 確保你的 config 有定義 SEED
  inline static uint64_t edge_hash[NUM_EDGES];
  inline static uint64_t box_hash[NUM_BOXES];
  inline static uint64_t side_hash;
};
// ==============================================================================
// Transposition Table 結構定義
// ==============================================================================
enum class Bound : char { NO= 0, EXACT= 1, UPPER= 2, LOWER= 3 };
struct TT_out {
  TT_out(): bound(Bound::NO), value(0), depth(-1) {}
  Bound bound;
  int value;
  int depth;
};
struct TT_entry {
  Game_state st;
  TT_out tt_out;
};
// ==============================================================================
// TT 類別 (拔除泛型，專門為 Game_state 設計)
// ==============================================================================
class TT {
public:
  using Key= uint64_t;
  using Bucket= std::vector<TT_entry>;
  static constexpr size_t bucket_limit= 4;
  // 分為兩個 cap，先剔除 noexact，後剔除 exact
  size_t capacity;
  size_t exact_cur_cap;
  // vector idx 代表 深度
  // vector val 代表 LRU
  std::vector<std::list<Key>> exact_depth_lru_bucket;
  // 在 LRU 需要 O(N) 找資料，太慢。使用 map[key] = {depth, LRU iterator} 加速
  std::unordered_map<Key, std::pair<int, std::list<Key>::iterator>> exact_depth_lru_map;
  size_t noexact_cur_cap;
  std::vector<std::list<Key>> noexact_depth_lru_bucket;
  std::unordered_map<Key, std::pair<int, std::list<Key>::iterator>> noexact_depth_lru_map;
  // 主要儲存 Table, 使用 Open Chaining
  std::unordered_map<Key, Bucket> table;
  // LRU Bucket for depth
  explicit TT(size_t capacity)
      : capacity(capacity), exact_cur_cap(0), exact_depth_lru_bucket(62),
        noexact_cur_cap(0), noexact_depth_lru_bucket(62) {}
  /*
   */
  bool lookup(const Game_state& query, TT_out& tt_out) {
    auto key= Zobrist::hash(query);
    auto it= table.find(key);
    if(it == table.end()) return false;
    for(const auto& entry: it->second) {
      if(entry.st.edges == query.edges &&
          entry.st.boxes_captured == query.boxes_captured &&
          entry.st.current_player == query.current_player) {
        tt_out= entry.tt_out; // 簡化賦值
        return true;
      }
    }
    return false;
  }
  /*
   */
  void insert(const Game_state& st, const TT_out& tt_out) {
    auto key= Zobrist::hash(st);
    auto& bucket= table[key];
    // 1. 存在
    for(auto& e: bucket) {
      if(st.edges == e.st.edges && st.boxes_captured == e.st.boxes_captured &&
          st.current_player == e.st.current_player) {
        bool should_replace= false;
        // 策略 A: 如果新結果是 EXACT，而舊結果不是，絕對升級
        if(tt_out.bound == Bound::EXACT && e.tt_out.bound != Bound::EXACT) {
          should_replace= true;
        }
        // 策略 B: 如果深度更深 (或相等)，代表算得更準，進行替換
        else if(tt_out.depth >= e.tt_out.depth) {
          should_replace= true;
        }
        if(should_replace) { e.tt_out= tt_out; }
        // 更新 LRU
        touch_depth_lru(key, e.tt_out);
        return;
      }
    }
    // 2. 不存在
    bucket.push_back({ st, tt_out });
    if(bucket.size() > bucket_limit) { bucket.erase(bucket.begin()); }
    touch_depth_lru(key, tt_out);
    // 3. 容量超標
    if(exact_cur_cap + noexact_cur_cap >= capacity) {
      bool kicked= false;
      // 從小深度到高深度
      for(size_t i= 0; i < noexact_depth_lru_bucket.size(); ++i) {
        auto& lru= noexact_depth_lru_bucket[i];
        if(!lru.empty()) {
          // 移除最老元素
          Key old= lru.back();
          noexact_cur_cap--;
          lru.pop_back();
          noexact_depth_lru_map.erase(old);
          table.erase(old);
          kicked= true;
          break;
        }
      }
      if(kicked) return;
      // 沒有 noexact，開始對 exact 的低深度下手
      for(size_t i= 0; i < exact_depth_lru_bucket.size(); ++i) {
        auto& lru= exact_depth_lru_bucket[i];
        if(!lru.empty()) {
          Key old= lru.back();
          exact_cur_cap--;
          lru.pop_back();
          exact_depth_lru_map.erase(old);
          table.erase(old);
          kicked= true;
          break;
        }
      }
    }
  }
private:
  // --------------------------------------------------------------------------
  // LRU 控制邏輯 (修復跨邊界轉換的 Ghost Leak)
  // --------------------------------------------------------------------------
  void touch_depth_lru(const Key key, const int depth, Bound bound) {
    int safe_depth= std::max(0, std::min(depth, (int)exact_depth_lru_bucket.size() - 1));
    if(bound == Bound::EXACT) {
      auto it_no= noexact_depth_lru_map.find(key);
      // 1. exact 資料已存在於 noexact，把 noexact 中的移除，等等轉放到 exact
      if(it_no != noexact_depth_lru_map.end()) {
        int old_depth= it_no->second.first;
        noexact_depth_lru_bucket[old_depth].erase(it_no->second.second);
        noexact_depth_lru_map.erase(it_no);
        noexact_cur_cap--;
      }
      // 2. 正常流程
      // it 包含 key 的深度和 lru 位置
      auto it= exact_depth_lru_map.find(key);
      // 新的 depth lru，放置的目標位置
      auto& new_list= exact_depth_lru_bucket[safe_depth];
      // exact depth lru 裡已存在
      if(it != exact_depth_lru_map.end()) {
        // 把舊 depth 的資料，放到新 depth，裡頭的 LRU 的最前端
        int old_depth= it->second.first;
        auto& old_list= exact_depth_lru_bucket[old_depth];
        new_list.splice(new_list.begin(), old_list, it->second.second);
        it->second.first= safe_depth;
      }
      // 沒有這個資料，新增
      else {
        exact_cur_cap++;
        new_list.push_front(key);
        exact_depth_lru_map[key]= { safe_depth, new_list.begin() };
      }
    } else /* UPPER or LOWER */ {
      auto it_ex= exact_depth_lru_map.find(key);
      // 若在 exact，刪
      if(it_ex != exact_depth_lru_map.end()) {
        int old_depth= it_ex->second.first;
        exact_depth_lru_bucket[old_depth].erase(it_ex->second.second);
        exact_depth_lru_map.erase(it_ex);
        exact_cur_cap--;
      }
      // 正常的 Noexact 更新邏輯
      auto it= noexact_depth_lru_map.find(key);
      auto& new_list= noexact_depth_lru_bucket[safe_depth];
      if(it != noexact_depth_lru_map.end()) {
        int old_depth= it->second.first;
        auto& old_list= noexact_depth_lru_bucket[old_depth];
        new_list.splice(new_list.begin(), old_list, it->second.second);
        it->second.first= safe_depth;
      } else {
        noexact_cur_cap++;
        new_list.push_front(key);
        noexact_depth_lru_map[key]= { safe_depth, new_list.begin() };
      }
    }
  }
  inline void touch_depth_lru(Key key, const TT_out& out) {
    touch_depth_lru(key, out.depth, out.bound);
  }
public:
  void print_lru_size() const {
    for(size_t i= 0; i < exact_depth_lru_bucket.size(); ++i) {
      const auto& lruex= exact_depth_lru_bucket[i];
      const auto& lrunoex= noexact_depth_lru_bucket[i];
      if(lruex.empty() && lrunoex.empty()) continue;
      std::cout << "[" << lruex.size() << ", " << lrunoex.size() << "](" << i << ")\n";
    }
  }
};
