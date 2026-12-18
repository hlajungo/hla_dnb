#pragma once
#include "hla_dnb/jit/jit.hpp"
#include <cstdint>
#include <string>
namespace hla_dnb::run {
void run_validate(jit::Jit_board board, jit::Jit_ai ai1, jit::Jit_ai ai2,
    int num_max_empty_e, int num_run, const std::string& log_file, uint32_t seed,
    const std::string& tag);
void run_validate_internal(int num_max_empty_e, int num_run, const std::string& log_file,
    uint32_t seed, const std::string& tag);
} // namespace hla_dnb::run
