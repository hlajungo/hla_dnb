#pragma once
#include "hla_dnb/ai/registry.hpp"
#include "hla_dnb/tt/tt_global.hpp"
#include <CLI/CLI.hpp>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <string>
#include <string_view>
namespace hla_dnb::hla_dnb::cli {
inline constexpr int BOARD_MIN_DIM= 1;
inline constexpr int BOARD_MAX_DIM= 7;
inline constexpr int MAX_BOARD_EDGES= 2 * BOARD_MAX_DIM * (BOARD_MAX_DIM + 1);
inline constexpr int MAX_BOARD_BOXES= BOARD_MAX_DIM * BOARD_MAX_DIM;
inline constexpr int TT_MAX_POWER= 30;
inline constexpr int TT_MAX_CAPACITY= 1 << TT_MAX_POWER;
inline constexpr int TT_DEFAULT_POWER= 24;
inline constexpr int TT_DEFAULT_CAPACITY= 1 << TT_DEFAULT_POWER;
inline constexpr std::size_t TT_BUCKET_BYTES= sizeof(::hla_dnb::tt::TT_Bucket);
inline std::string format_tt_ram_bytes(std::uint64_t bytes) {
  constexpr std::uint64_t GiB= 1ULL << 30;
  constexpr std::uint64_t MiB= 1ULL << 20;
  constexpr std::uint64_t KiB= 1ULL << 10;
  if(bytes >= GiB && (bytes % GiB) == 0) return std::format("{}GiB", bytes / GiB);
  if(bytes >= MiB && (bytes % MiB) == 0) return std::format("{}MiB", bytes / MiB);
  if(bytes >= KiB && (bytes % KiB) == 0) return std::format("{}KiB", bytes / KiB);
  return std::format("{}B", bytes);
}
inline std::string format_tt_power_ram(int power) {
  const std::uint64_t bytes=
      (1ULL << power) * static_cast<std::uint64_t>(TT_BUCKET_BYTES);
  return std::format("2^{}≈{}", power, format_tt_ram_bytes(bytes));
}
inline std::string format_tt_size_help(std::string_view label, bool per_ai_note= false) {
  const std::string scope_note=
      per_ai_note ? "single AI only; total RAM = AI1 + AI2; " : "";
  return std::format("{} ({}default: {} = {}; {} bytes/bucket).\n"
                     "Valid: 0 (non-TT AIs only) or 2^k in [1, {}] (2^0..2^{}).\n"
                     "RAM estimate{}: {}, {}, {}, {}.",
      label, scope_note, TT_DEFAULT_CAPACITY, format_tt_power_ram(TT_DEFAULT_POWER),
      TT_BUCKET_BYTES, TT_MAX_CAPACITY, TT_MAX_POWER, per_ai_note ? " (per AI)" : "",
      format_tt_power_ram(20), format_tt_power_ram(24), format_tt_power_ram(28),
      format_tt_power_ram(TT_MAX_POWER));
}
inline std::string format_ai_help(std::string_view label, bool include_default= false) {
  const auto& registry= ai::AIRegistry::instance();
  std::string out(label);
  if(include_default) {
    out+= " (default: ";
    out+= registry.default_name();
    out+= ")";
  }
  out+= ":\n";
  out+= registry.format_help_list();
  return out;
}
inline CLI::Validator make_tt_size_validator() {
  return CLI::Validator(
      [](std::string& input) -> std::string {
        try {
          std::size_t idx= 0;
          const long long val= std::stoll(input, &idx, 10);
          if(idx != input.size()) {
            return std::format(
                "TT size must be an integer (0 for non-TT AIs only, or power of two in "
                "[1, {}]), got: '{}'",
                TT_MAX_CAPACITY, input);
          }
          if(val < 0 || val > TT_MAX_CAPACITY) {
            return std::format(
                "TT size out of range: must be 0 (non-TT AIs only) or power of two in "
                "[1, {}] (2^0..2^{}), got: {}",
                TT_MAX_CAPACITY, TT_MAX_POWER, input);
          }
          if(val != 0 && (val & (val - 1)) != 0) {
            return std::format(
                "TT size must be 0 (non-TT AIs only) or a power of two (2^k, max {}), "
                "got: {}",
                TT_MAX_CAPACITY, input);
          }
          return {};
        } catch(const std::exception&) {
          return std::format(
              "TT size must be an integer (0 for non-TT AIs only, or power of two in "
              "[1, {}]), got: '{}'",
              TT_MAX_CAPACITY, input);
        }
      },
      "0|2^k[1..2^30]", "TTSizePowerOfTwo");
}
inline CLI::Validator make_binary_edges_validator() {
  return CLI::Validator(
      [](std::string& input) -> std::string {
        if(input.empty()) { return "Edges binary string must not be empty"; }
        if(input.size() > static_cast<std::size_t>(MAX_BOARD_EDGES)) {
          return std::format(
              "Edges binary string length exceeds maximum 7x7 board edges ({}), got "
              "length: {}",
              MAX_BOARD_EDGES, input.size());
        }
        for(char ch: input) {
          if(ch != '0' && ch != '1') {
            return std::format("Edges must contain only '0' or '1', found '{}'", ch);
          }
        }
        return {};
      },
      "BIN[0/1]", "BinaryEdges");
}
inline void validate_ai_tt_compatibility(
    std::string_view opt_name, std::string_view ai_name, int tt_size) {
  const auto* meta= ai::AIRegistry::instance().find(ai_name);
  if(meta && meta->uses_tt && tt_size == 0) {
    throw CLI::ValidationError(std::string(opt_name),
        std::format("AI '{}' uses a Transposition Table and requires a positive "
                    "power-of-two TT size (0 is only allowed for non-TT AIs)",
            ai_name));
  }
}
} // namespace hla_dnb::hla_dnb::cli
