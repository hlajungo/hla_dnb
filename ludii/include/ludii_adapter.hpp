#pragma once
#include "ludii_ai_factory.hpp"
#include "ludii_client.hpp"
#include "ludii_protocol.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace hla_dnb::ludii {

class Ludii_adapter {
private:
  int ludii_port_;
  int player_id_;
  int expected_ludii_player_;
  int time_limit_ms_;
  Ludii_client client_;
  std::unique_ptr<Ludii_ai_engine> engine_;

public:
  Ludii_adapter(int ludii_port, int player_id, std::unique_ptr<Ludii_ai_engine> engine,
      int time_limit_ms= 5000)
      : ludii_port_(ludii_port),
        player_id_(player_id),
        expected_ludii_player_(player_id + 1),
        time_limit_ms_(time_limit_ms),
        client_(ludii_port),
        engine_(std::move(engine)) {}

  int run() {
    if(!engine_) {
      std::cerr << "[Ludii_adapter] Null AI engine.\n";
      return 1;
    }
    if(!client_.init_reply_listener()) { return 1; }

    std::cout << "[Ludii_adapter] Started | board=" << core::BOARD_H << "x"
              << core::BOARD_W << " | ai=" << engine_->name()
              << " | time_limit="
              << (time_limit_ms_ > 0 ? std::to_string(time_limit_ms_) + "ms"
                                     : std::string("unlimited"))
              << " | ludii_port=" << ludii_port_
              << " | reply_port=" << client_.get_reply_port()
              << " | player_id=" << player_id_
              << " (Ludii player " << expected_ludii_player_ << ")\n";

    constexpr auto poll_interval= std::chrono::milliseconds(50);
    constexpr int idle_legal_check_interval= 10;
    constexpr int empty_legal_confirm_threshold= 2;
    int idle_polls= 0;
    int empty_legal_streak= 0;

    while(true) {
      const std::string player_resp= client_.send_command("player");
      if(player_resp.empty()) {
        std::this_thread::sleep_for(poll_interval);
        continue;
      }

      const int current_player= Ludii_protocol::parse_player_response(player_resp);
      if(current_player == 0) {
        std::cout << "[Ludii_adapter] Received player 0. Game finished.\n";
        return 0;
      }

      if(current_player != expected_ludii_player_) {
        ++idle_polls;
        if(idle_polls >= idle_legal_check_interval || empty_legal_streak > 0) {
          idle_polls= 0;
          const std::string legal_resp= client_.send_command("legal");
          if(Ludii_protocol::is_empty_legal_response(legal_resp)) {
            if(++empty_legal_streak >= empty_legal_confirm_threshold) {
              std::cout
                  << "[Ludii_adapter] Received empty legal move list. Game finished.\n";
              return 0;
            }
          } else if(!legal_resp.empty()) {
            empty_legal_streak= 0;
          }
        }
        std::this_thread::sleep_for(poll_interval);
        continue;
      }

      idle_polls= 0;
      const std::string legal_resp= client_.send_command("legal");
      if(Ludii_protocol::is_empty_legal_response(legal_resp)) {
        if(++empty_legal_streak >= empty_legal_confirm_threshold) {
          std::cout << "[Ludii_adapter] Received empty legal move list. Game finished.\n";
          return 0;
        }
        std::this_thread::sleep_for(poll_interval);
        continue;
      }

      const std::vector<Legal_move_entry> legal_moves=
          Ludii_protocol::parse_legal_response(legal_resp);
      if(legal_moves.empty()) {
        std::this_thread::sleep_for(poll_interval);
        continue;
      }
      empty_legal_streak= 0;

      const core::Position pos=
          Ludii_protocol::build_position_from_legal(legal_moves, player_id_);
      const int depth= core::Position::get_empty_edge_num(pos.edges);
      int completed_depth= depth;
      const ai::Search_result res=
          engine_->search(pos, depth, time_limit_ms_, &completed_depth);

      auto it= std::find_if(legal_moves.begin(), legal_moves.end(),
          [&](const Legal_move_entry& e) { return e.local_edge == res.best_move; });

      Legal_move_entry chosen{};
      if(it != legal_moves.end()) {
        chosen= *it;
      } else {
        std::cerr << "[Ludii_adapter] Warning: best_move " << res.best_move
                  << " not found in legal list; falling back to first legal move.\n";
        chosen= legal_moves.front();
      }

      const std::string move_cmd= "move " + std::to_string(chosen.move_index);
      const std::string move_resp= client_.send_command(move_cmd);
      const bool move_ok= Ludii_protocol::parse_move_response(move_resp);

      std::cout << "[Ludii_adapter] Played move_index=" << chosen.move_index
                << " to_site=" << chosen.to_site
                << " local_edge=" << chosen.local_edge
                << " depth=" << completed_depth << "/" << depth
                << " score=" << res.best_score
                << " status=" << (move_ok ? "success" : "failure") << "\n";

      std::this_thread::sleep_for(poll_interval);
    }
  }
};

} // namespace hla_dnb::ludii
