#pragma once
#include "hla_dnb/core/position.hpp"
#include <cctype>
#include <sstream>
#include <string>
#include <vector>

namespace hla_dnb::ludii {

struct Legal_move_entry {
  int move_index;
  int to_site;
  int local_edge;
};

class Ludii_protocol {
public:
  static constexpr int ludii_to_local_edge(int ludii_to) {
    if(ludii_to < 0 || ludii_to >= core::NUM_EDGES) return -1;
    constexpr int stride= 2 * core::BOARD_W + 1;
    const int band= ludii_to / stride;
    const int rem= ludii_to % stride;
    if(rem < core::BOARD_W) {
      const int r= core::BOARD_H - band;
      const int c= rem;
      if(r < 0 || r > core::BOARD_H) return -1;
      return core::Position::hor_idx(r, c);
    }
    const int r= core::BOARD_H - 1 - band;
    const int c= rem - core::BOARD_W;
    if(r < 0 || r >= core::BOARD_H) return -1;
    return core::Position::ver_idx(r, c);
  }

  static constexpr int local_edge_to_ludii(int local_edge) {
    if(local_edge < 0 || local_edge >= core::NUM_EDGES) return -1;
    constexpr int stride= 2 * core::BOARD_W + 1;
    if(local_edge < core::NUM_H_EDGES) {
      const int r= local_edge / core::BOARD_W;
      const int c= local_edge % core::BOARD_W;
      const int band= core::BOARD_H - r;
      return band * stride + c;
    }
    const int v= local_edge - core::NUM_H_EDGES;
    const int r= v / (core::BOARD_W + 1);
    const int c= v % (core::BOARD_W + 1);
    const int band= core::BOARD_H - 1 - r;
    return band * stride + core::BOARD_W + c;
  }

  static int parse_player_response(const std::string& resp) {
    const size_t pos= resp.find("player");
    if(pos == std::string::npos) return -1;
    size_t i= pos + 6;
    while(i < resp.size() && std::isspace(static_cast<unsigned char>(resp[i]))) {
      ++i;
    }
    if(i >= resp.size() || !std::isdigit(static_cast<unsigned char>(resp[i]))) {
      return -1;
    }
    int val= 0;
    while(i < resp.size() && std::isdigit(static_cast<unsigned char>(resp[i]))) {
      val= val * 10 + (resp[i] - '0');
      ++i;
    }
    return (val >= 0 && val <= 2) ? val : -1;
  }

  static std::vector<Legal_move_entry> parse_legal_response(const std::string& resp) {
    std::vector<Legal_move_entry> entries;
    std::istringstream iss(resp);
    std::string line;
    while(std::getline(iss, line)) {
      if(line.empty()) continue;
      if(line.rfind("legal", 0) == 0) continue;

      const size_t dash_pos= line.find('-');
      if(dash_pos == std::string::npos) continue;

      size_t idx_start= 0;
      while(idx_start < dash_pos &&
            std::isspace(static_cast<unsigned char>(line[idx_start]))) {
        ++idx_start;
      }
      if(idx_start >= dash_pos ||
          !std::isdigit(static_cast<unsigned char>(line[idx_start]))) {
        continue;
      }

      int move_index= 0;
      for(size_t i= idx_start; i < dash_pos; ++i) {
        if(!std::isdigit(static_cast<unsigned char>(line[i]))) break;
        move_index= move_index * 10 + (line[i] - '0');
      }

      const size_t to_pos= line.find("to=", dash_pos);
      if(to_pos == std::string::npos) continue;

      size_t val_pos= to_pos + 3;
      if(val_pos >= line.size() ||
          !std::isdigit(static_cast<unsigned char>(line[val_pos]))) {
        continue;
      }

      int to_site= 0;
      while(val_pos < line.size() &&
            std::isdigit(static_cast<unsigned char>(line[val_pos]))) {
        to_site= to_site * 10 + (line[val_pos] - '0');
        ++val_pos;
      }

      const int local_edge= ludii_to_local_edge(to_site);
      if(local_edge >= 0) {
        entries.push_back(Legal_move_entry{move_index, to_site, local_edge});
      }
    }
    return entries;
  }

  static bool parse_move_response(const std::string& resp) {
    return resp.find("move success") != std::string::npos;
  }

  static bool is_empty_legal_response(const std::string& resp) {
    if(resp.rfind("legal", 0) != 0) return false;
    std::istringstream iss(resp);
    std::string line;
    bool saw_header= false;
    while(std::getline(iss, line)) {
      size_t first= 0;
      while(first < line.size() &&
            std::isspace(static_cast<unsigned char>(line[first]))) {
        ++first;
      }
      if(first == line.size()) continue;
      if(!saw_header && line.compare(first, 5, "legal") == 0) {
        saw_header= true;
        continue;
      }
      return false;
    }
    return saw_header;
  }

  static bool infer_square_board_from_edges(int num_edges, int& out_h, int& out_w) {
    for(int n= 1; n <= 7; ++n) {
      if(2 * n * (n + 1) == num_edges) {
        out_h= n;
        out_w= n;
        return true;
      }
    }
    return false;
  }

  static core::Position build_position_from_legal(
      const std::vector<Legal_move_entry>& legal_moves, int my_player_id) {
    core::edge_t legal_mask= 0;
    for(const auto& entry: legal_moves) {
      core::Position::set_bit(legal_mask, entry.local_edge);
    }
    core::Position pos;
    pos.edges= core::VALID_EDGES_MASK & (~legal_mask);
    pos.relative_score= 0;
    pos.current_player= (my_player_id != 0);
    return pos;
  }
};

#if HLA_DNB_BOARD_H == 3 && HLA_DNB_BOARD_W == 3
static_assert(Ludii_protocol::ludii_to_local_edge(0) == 9);
static_assert(Ludii_protocol::ludii_to_local_edge(1) == 10);
static_assert(Ludii_protocol::ludii_to_local_edge(2) == 11);
static_assert(Ludii_protocol::ludii_to_local_edge(3) == 20);
static_assert(Ludii_protocol::ludii_to_local_edge(6) == 23);
static_assert(Ludii_protocol::ludii_to_local_edge(7) == 6);
static_assert(Ludii_protocol::ludii_to_local_edge(10) == 16);
static_assert(Ludii_protocol::ludii_to_local_edge(14) == 3);
static_assert(Ludii_protocol::ludii_to_local_edge(17) == 12);
static_assert(Ludii_protocol::ludii_to_local_edge(21) == 0);
static_assert(Ludii_protocol::ludii_to_local_edge(22) == 1);
static_assert(Ludii_protocol::ludii_to_local_edge(23) == 2);
#endif

static_assert([]() constexpr {
  for(int i= 0; i < core::NUM_EDGES; ++i) {
    const int local= Ludii_protocol::ludii_to_local_edge(i);
    if(local < 0 || local >= core::NUM_EDGES) return false;
    if(Ludii_protocol::local_edge_to_ludii(local) != i) return false;
  }
  return true;
}());

} // namespace hla_dnb::ludii
