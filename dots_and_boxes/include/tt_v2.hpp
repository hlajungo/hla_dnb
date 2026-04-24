#pragma once
//#include "config.hpp"
#include "game.hpp"
#include "monitor_stat.hpp"
#include <algorithm>
#include <iostream>
#include <list>
//#include <random>
#include "zobrist_v2.hpp"
#include <unordered_map>
#include <vector>
// ==============================================================================
// Transposition Table 結構定義 (保持不變)
// ==============================================================================
enum class Bound_v2 : char { NO= 0, EXACT= 1, UPPER= 2, LOWER= 3 };
struct TT_out_v2 {
  TT_out_v2(): bound(Bound_v2::NO), value(0), depth(-1) {}
  Bound_v2 bound;
  int value;
  int depth;
};
struct TT_entry_v2 {
  std::bitset<NUM_EDGES> edges;
  TT_out_v2 tt_out;
};
// ==============================================================================
// TT_v2 類別
// ==============================================================================
template<typename Tracker= Dummy_stats> class TT_v2 {
public:
  using Key= uint64_t;
  using Bucket= std::vector<TT_entry_v2>;
  static constexpr size_t bucket_limit= 4;
  size_t capacity;
  size_t exact_cur_cap;
  std::vector<std::list<Key>> exact_depth_lru_bucket;
  std::unordered_map<Key, std::pair<int, typename std::list<Key>::iterator>>
      exact_depth_lru_map;
  size_t noexact_cur_cap;
  std::vector<std::list<Key>> noexact_depth_lru_bucket;
  std::unordered_map<Key, std::pair<int, typename std::list<Key>::iterator>>
      noexact_depth_lru_map;
  std::unordered_map<Key, Bucket> table;
  // 新增 Tracker 指標
  Tracker* tracker;
  // 建構子接收 Tracker 指標
  explicit TT_v2(size_t capacity, Tracker* tracker_ptr= nullptr)
      : capacity(capacity), exact_cur_cap(0), exact_depth_lru_bucket(62),
        noexact_cur_cap(0), noexact_depth_lru_bucket(62), tracker(tracker_ptr) {}
  // 乾淨的 lookup，不再需要 current_depth
  bool lookup(const Game_state& query, TT_out_v2& tt_out) {
    if(tracker) tracker->on_tt_lookup();
    auto key= Zobrist_v2::hash(query);
    auto it= table.find(key);
    if(it == table.end()) return false;
    for(const auto& entry: it->second) {
      if(entry.edges == query.edges) {
        if(tracker) tracker->on_tt_hit(); // 單純紀錄命中
        tt_out= entry.tt_out;
        return true;
      }
    }
    if(tracker) tracker->on_tt_collision();
    return false;
  }
  void insert(const Game_state& st, const TT_out_v2& tt_out) {
    auto key= Zobrist_v2::hash(st);
    auto& bucket= table[key];
    for(auto& e: bucket) {
      if(st.edges == e.edges) {
        bool should_replace= false;
        if(tt_out.bound == Bound_v2::EXACT && e.tt_out.bound != Bound_v2::EXACT) {
          should_replace= true;
        } else if(tt_out.depth >= e.tt_out.depth) {
          should_replace= true;
        }
        if(should_replace) { e.tt_out= tt_out; }
        touch_depth_lru(key, e.tt_out);
        return;
      }
    }
    bucket.push_back({ st.edges, tt_out });
    if(bucket.size() > bucket_limit) { bucket.erase(bucket.begin()); }
    touch_depth_lru(key, tt_out);
    // 3. 容量超標 (LRU 替換邏輯)
    if(exact_cur_cap + noexact_cur_cap >= capacity) {
      bool kicked= false;
      for(size_t i= 0; i < noexact_depth_lru_bucket.size(); ++i) {
        auto& lru= noexact_depth_lru_bucket[i];
        if(!lru.empty()) {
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
  void touch_depth_lru(const Key key, const int depth, Bound_v2 bound) {
    int safe_depth= std::max(0, std::min(depth, (int)exact_depth_lru_bucket.size() - 1));
    if(bound == Bound_v2::EXACT) {
      auto it_no= noexact_depth_lru_map.find(key);
      if(it_no != noexact_depth_lru_map.end()) {
        int old_depth= it_no->second.first;
        noexact_depth_lru_bucket[old_depth].erase(it_no->second.second);
        noexact_depth_lru_map.erase(it_no);
        noexact_cur_cap--;
      }
      auto it= exact_depth_lru_map.find(key);
      auto& new_list= exact_depth_lru_bucket[safe_depth];
      if(it != exact_depth_lru_map.end()) {
        int old_depth= it->second.first;
        auto& old_list= exact_depth_lru_bucket[old_depth];
        new_list.splice(new_list.begin(), old_list, it->second.second);
        it->second.first= safe_depth;
      } else {
        exact_cur_cap++;
        new_list.push_front(key);
        exact_depth_lru_map[key]= { safe_depth, new_list.begin() };
      }
    } else {
      auto it_ex= exact_depth_lru_map.find(key);
      if(it_ex != exact_depth_lru_map.end()) {
        int old_depth= it_ex->second.first;
        exact_depth_lru_bucket[old_depth].erase(it_ex->second.second);
        exact_depth_lru_map.erase(it_ex);
        exact_cur_cap--;
      }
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
  inline void touch_depth_lru(Key key, const TT_out_v2& out) {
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
