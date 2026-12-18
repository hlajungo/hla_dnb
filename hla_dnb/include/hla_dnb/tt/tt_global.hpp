#pragma once
#include "hla_dnb/core/fixed_vector.hpp"
#include "hla_dnb/core/position.hpp"
//#include "hla_dnb/eval/subboard.hpp"
#include <algorithm>
#include <cstdint>
namespace hla_dnb::tt {
constexpr bool VERBOSE_TT= false;
constexpr int DISKTT_BOUND= 10;
// ==============================================================================
// TT 結構定義 (記憶體極限對齊版)
// ==============================================================================
enum class Bound : uint8_t { NO= 0, EXACT= 1, UPPER= 2, LOWER= 3 };
struct TT_out {
  int16_t value;      // 2 bytes: Negamax 視角的相對分數
  int8_t depth;       // 1 byte : 剩餘搜尋深度
  Bound bound;        // 1 byte : 節點邊界類型
  uint8_t best_move;  // 1 byte : 最佳步的 Edge Index
  uint8_t padding[3]; // 3 bytes: 填充，讓整個 struct 完美對齊到 8 Bytes
  TT_out(): value(0), depth(-1), bound(Bound::NO), best_move(255) {}
};
struct TT_entry {
  uint64_t key;  // 8 bytes
  TT_out tt_out; // 8 bytes
  // 總計 16 bytes。初始化為 ~0ULL 代表空槽位
  TT_entry(): key(~0ULL) {}
};
struct TT_Bucket {
  TT_entry depth_entry;  // Slot 1: 深度優先 (只被更深或相等的搜尋覆蓋)
  TT_entry always_entry; // Slot 2: 最新優先 (永遠覆蓋)
                         // 總計 32 bytes。
};
// ==============================================================================
// 完美 Bitboard 雜湊
// ==============================================================================
namespace bit_hash {
inline uint64_t mix_hash(uint64_t key) {
  key^= key >> 30;
  key*= 0xbf58476d1ce4e5b9ULL;
  key^= key >> 27;
  key*= 0x94d049bb133111ebULL;
  key^= key >> 31;
  return key;
}
inline uint64_t get_hash(const core::Position& st) {
  if constexpr(sizeof(core::edge_t) <= 8) {
    return mix_hash(static_cast<uint64_t>(st.edges));
  } else {
    uint64_t low= static_cast<uint64_t>(st.edges);
    uint64_t high= static_cast<uint64_t>(st.edges >> 64);
    return mix_hash(low) ^ mix_hash(high ^ 0x9e3779b97f4a7c15ULL);
  }
}
//inline uint64_t get_subboard_hash(
//const core::Fixed_vector<eval::Subboard_context, core::MAX_SUBBOARD>& sub_ctxs) {
//core::Fixed_vector<uint64_t, core::MAX_SUBBOARD> hashes;
//for(const auto& ctx: sub_ctxs) {
//hashes.push_back(mix_hash(static_cast<uint64_t>(ctx.canonical)));
//}
//std::sort(hashes.begin(), hashes.end());
//uint64_t final_hash= 0;
//for(size_t i= 0; i < hashes.size(); ++i) {
//final_hash^=
//hashes[i] + 0x9E3779B97F4A7C15ULL + (final_hash << 6) + (final_hash >> 2);
//}
//return final_hash;
//}
// 嚴格禁止使用 std::vector，強制改用 Fixed_vector 避免 Heap 分配
//inline uint64_t get_subboard_stuckboard_hash(
//const core::Fixed_vector<eval::Subboard_context, core::MAX_SUBBOARD>& active_ctxs,
//int loony_endgame_score) {
//core::Fixed_vector<uint64_t, core::MAX_SUBBOARD> hashes;
//// 1. Hash 活著的例外子棋局 (形狀決定戰術)
//for(const auto& ctx: active_ctxs) {
//hashes.push_back(mix_hash(static_cast<uint64_t>(ctx.canonical)));
//}
//std::sort(hashes.begin(), hashes.end());
//uint64_t final_hash= 0;
//for(size_t i= 0; i < hashes.size(); ++i) {
//final_hash^=
//hashes[i] + 0x9E3779B97F4A7C15ULL + (final_hash << 6) + (final_hash >> 2);
//}
//// 2. Hash 提款分數 (價值決定意願)
//uint64_t score_sig= static_cast<uint64_t>(loony_endgame_score);
//final_hash^= mix_hash(score_sig ^ 0xDEADBEEFCAFE0000ULL);
//return final_hash;
//}
} // namespace bit_hash
} // namespace hla_dnb::tt
