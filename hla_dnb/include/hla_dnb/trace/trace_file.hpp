#pragma once
#include "hla_dnb/core/position.hpp"
#include <cstdint>
namespace hla_dnb::trace {
#pragma pack(push, 1)
struct Trace_header {
  uint8_t h;
  uint8_t w;
  uint8_t edge_t_size;
  uint8_t relative_score_t_size;
};
struct Trace_entry {
  core::edge_t board;
  core::relative_score_t alpha;
  core::relative_score_t beta;
};
#pragma pack(pop)
} // namespace hla_dnb::trace
