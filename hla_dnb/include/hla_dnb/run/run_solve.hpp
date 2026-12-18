#pragma once
#include "hla_dnb/jit/jit.hpp"
#include <cstdint>
#include <string>

namespace hla_dnb::run {
void run_solve(jit::Jit_board board, jit::Jit_ai ai, const std::string& stats_type,
    const std::string& edges_bin, int relative_score, int current_player,
    const std::string& out_file, uint32_t seed);
    
void run_solve_internal(jit::Jit_ai ai, const std::string& stats_type,
    const std::string& edges_bin, int relative_score, int current_player,
    const std::string& out_file, uint32_t seed);
} // namespace hla_dnb::run
