#pragma once
#ifndef HLA_DNB_STUCK_BOARD_THRESHOLD
#define HLA_DNB_STUCK_BOARD_THRESHOLD 9999
#endif
#ifndef HLA_DNB_NUM_THREADS
#define HLA_DNB_NUM_THREADS 1
#endif
namespace hla_dnb::ai {
constexpr int STUCK_BOARD_THRESHOLD= HLA_DNB_STUCK_BOARD_THRESHOLD;
constexpr int NUM_THREADS= HLA_DNB_NUM_THREADS;
constexpr int INF= 1000000;
constexpr int SEED= 42;
} // namespace hla_dnb::ai
