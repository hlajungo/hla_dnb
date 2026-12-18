#include "hla_dnb/trace/trace_logger.hpp"
#include <cstring>
namespace hla_dnb::trace {
namespace {
uint8_t count_empty_edges(core::edge_t board) {
  int occupied= core::Position::get_edge_num(board);
  return static_cast<uint8_t>(core::NUM_EDGES - occupied);
}
Trace_tree_header make_initial_tree_header() {
  Trace_tree_header h;
  h.reset(core::BOARD_H, core::BOARD_W);
  return h;
}
} // namespace
Trace_logger::Trace_logger(const std::string& path, size_t buf_size)
    : Async_buffer_logger<Trace_header, Trace_entry>(path,
          Trace_header{ static_cast<uint8_t>(core::BOARD_H),
              static_cast<uint8_t>(core::BOARD_W),
              static_cast<uint8_t>(sizeof(core::edge_t)),
              static_cast<uint8_t>(sizeof(core::relative_score_t)) },
          buf_size) {}
Trace_tree_logger::Trace_tree_logger(const std::string& path, size_t buf_size)
    : Async_buffer_logger<Trace_tree_header, Trace_tree_entry>(
          path, make_initial_tree_header(), buf_size) {}
void Trace_tree_logger::finalize_and_sort(Trace_tree_header& final_header,
    const std::unordered_map<core::edge_t,
        std::vector<std::pair<core::edge_t, Visited_status>>, Edge_hash>& extra_visits,
    const std::vector<core::edge_t>& pv_boards) {
  // 1. 確保雙緩衝佇列中的所有條目都已寫入磁碟
  stop_and_flush();
  // 2. 讀回已寫入的節點條目
  std::ifstream in(filepath, std::ios::binary | std::ios::ate);
  if(!in) {
    std::cerr << "[FATAL] Trace_tree_logger failed to reopen file for sorting!\n";
    return;
  }
  std::streamsize file_size= in.tellg();
  if(file_size < static_cast<std::streamsize>(sizeof(Trace_tree_header))) return;
  size_t N= static_cast<size_t>(file_size - sizeof(Trace_tree_header)) /
            sizeof(Trace_tree_entry);
  std::vector<Trace_tree_entry> entries(N);
  in.seekg(sizeof(Trace_tree_header), std::ios::beg);
  if(N > 0) {
    in.read(reinterpret_cast<char*>(entries.data()),
        static_cast<std::streamsize>(N * sizeof(Trace_tree_entry)));
  }
  in.close();
  // 3. 合併後續父節點來訪紀錄 (TT Hit 等未展開來訪)
  for(size_t i= 0; i < N; ++i) {
    auto it= extra_visits.find(entries[i].board);
    if(it != extra_visits.end()) {
      for(const auto& vp: it->second) { entries[i].add_visit(vp.first, vp.second); }
    }
  }
  // 4. O(N) 兩階段排序：
  // 第一階段：LSD Radix Sort 排列 Bitboard (8-bit 桶, 共 sizeof(edge_t) 輪)
  std::vector<Trace_tree_entry> temp(N);
  constexpr size_t RADIX_PASSES= sizeof(core::edge_t);
  for(size_t pass= 0; pass < RADIX_PASSES; ++pass) {
    size_t count[256]= { 0 };
    const size_t shift= pass * 8;
    for(size_t i= 0; i < N; ++i) {
      uint8_t byte_val= static_cast<uint8_t>((entries[i].board >> shift) & 0xFF);
      count[byte_val]++;
    }
    size_t pref[256];
    pref[0]= 0;
    for(size_t b= 1; b < 256; ++b) { pref[b]= pref[b - 1] + count[b - 1]; }
    for(size_t i= 0; i < N; ++i) {
      uint8_t byte_val= static_cast<uint8_t>((entries[i].board >> shift) & 0xFF);
      temp[pref[byte_val]++]= entries[i];
    }
    entries.swap(temp);
  }
  // 第二階段：Stable Counting Sort 排列空邊數 (0 ~ NUM_EDGES)
  size_t edge_counts[core::NUM_EDGES + 1]= { 0 };
  for(size_t i= 0; i < N; ++i) {
    uint8_t empty_cnt= count_empty_edges(entries[i].board);
    edge_counts[empty_cnt]++;
  }
  size_t edge_offsets[core::NUM_EDGES + 1];
  edge_offsets[0]= 0;
  for(size_t e= 1; e <= core::NUM_EDGES; ++e) {
    edge_offsets[e]= edge_offsets[e - 1] + edge_counts[e - 1];
  }
  for(size_t e= 0; e <= core::NUM_EDGES; ++e) {
    if(edge_counts[e] > 0) {
      final_header.mapping_table[e]= static_cast<core::edge_t>(edge_offsets[e]);
    } else {
      final_header.mapping_table[e]= static_cast<core::edge_t>(-1);
    }
  }
  size_t write_cursors[core::NUM_EDGES + 1];
  std::memcpy(write_cursors, edge_offsets, sizeof(edge_offsets));
  for(size_t i= 0; i < N; ++i) {
    uint8_t empty_cnt= count_empty_edges(entries[i].board);
    temp[write_cursors[empty_cnt]++]= entries[i];
  }
  entries.swap(temp);
  // 5. 利用已排序陣列二分查找填入 Header 的 PV 節點
  for(size_t p= 0; p < pv_boards.size() && p < core::NUM_EDGES; ++p) {
    core::edge_t target_b= pv_boards[p];
    uint8_t e_cnt= count_empty_edges(target_b);
    if(edge_counts[e_cnt] == 0) continue;
    size_t left= edge_offsets[e_cnt];
    size_t right= left + edge_counts[e_cnt] - 1;
    while(left <= right) {
      size_t mid= left + (right - left) / 2;
      if(entries[mid].board == target_b) {
        final_header.pv_nodes[p]= entries[mid];
        break;
      } else if(entries[mid].board < target_b) {
        left= mid + 1;
      } else {
        if(mid == 0) break;
        right= mid - 1;
      }
    }
  }
  // 6. 將最終 Header 與排序後的定長 Entries 寫回檔案
  std::ofstream out(filepath, std::ios::binary | std::ios::trunc);
  if(!out) {
    std::cerr << "[FATAL] Failed to write sorted trace tree file!\n";
    return;
  }
  out.write(reinterpret_cast<const char*>(&final_header), sizeof(Trace_tree_header));
  if(N > 0) {
    out.write(reinterpret_cast<const char*>(entries.data()),
        static_cast<std::streamsize>(N * sizeof(Trace_tree_entry)));
  }
  out.close();
}
} // namespace hla_dnb::trace
