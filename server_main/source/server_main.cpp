#include "State_io.hpp"
#include <Board_vision.hpp>
#include <ai/Negamax_tt_stuckboard_par.hpp>
#include <ai/Negamax_ttdisk_stuckboard.hpp>
#include <ai/Negamax_ttdisk_stuckboard_par.hpp>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <replxx.hxx>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
constexpr int ITER_DEEP_BASE= 10;
int parse_flexible_param(const std::string& arg, const std::string& key) {
  std::string val_str= arg;
  if(arg.find(key + "=") == 0) { val_str= arg.substr(key.length() + 1); }
  if(!val_str.empty() && val_str.back() == 's') { val_str.pop_back(); }
  try {
    return std::stoi(val_str);
  } catch(...) { return -1; }
}
class Server_app {
public:
  using command_handler= std::function<void(std::istringstream&)>;
  Server_app(): engine_(60, 1 << 27, 20), vision_(6, 6) {
    rx_.install_window_change_handler();
    register_commands();
  }
  void run() {
    std::cout << "Dots & Boxes Competition Server Started.\n";
    print_help();
    std::cout << "\n=== Initial Board State ===\n";
    game_logic::print_board(current_state_);
    std::cout << "===========================\n\n";
    while(true) {
      char const* cinput= rx_.input(">> ");
      if(cinput == nullptr) break;
      std::string line{ cinput };
      if(line.empty()) continue;
      rx_.history_add(line);
      std::istringstream iss(line);
      std::string cmd;
      iss >> cmd;
      if(cmd == "exit" || cmd == "quit") { break; }
      auto it= command_map_.find(cmd);
      if(it != command_map_.end()) {
        it->second(iss);
      } else {
        std::cout << "Unknown command. Type 'help' to see valid commands.\n";
      }
    }
  }
private:
  Negamax_tt_stuckboard_par<Dummy_stats> engine_;
  Game_state current_state_;
  std::vector<Game_state> state_history_;
  replxx::Replxx rx_;
  std::unordered_map<std::string, command_handler> command_map_;
  Board_vision vision_;
  int screen_offset_x_= 0;
  int screen_offset_y_= 0;
  void register_commands() {
    command_map_["help"]= [this](std::istringstream&) { print_help(); };
    command_map_["print"]= [this](std::istringstream&) {
      game_logic::print_board(current_state_);
      std::cout << "Board printed.\n";
    };
    command_map_["set_edge"]= [this](std::istringstream& iss) {
      std::string param;
      if(iss >> param) {
        int edge_idx= parse_flexible_param(param, "edge_idx");
        if(edge_idx >= 0 && edge_idx < NUM_EDGES) {
          if(!game_logic::test_bit(current_state_.edges, edge_idx)) {
            state_history_.push_back(current_state_);
            game_logic::make_move(current_state_, edge_idx);
            std::cout << "Edge " << edge_idx << " set.\n";
          } else {
            std::cout << "Error: Edge " << edge_idx << " is already drawn.\n";
          }
        } else {
          std::cout << "Error: Invalid edge_idx.\n";
        }
      } else {
        std::cout << "Usage: set_edge <idx>\n";
      }
    };
    command_map_["undo_edge"]= [this](std::istringstream&) {
      if(!state_history_.empty()) {
        current_state_= state_history_.back();
        state_history_.pop_back();
        std::cout << "Undo successful.\n";
      } else {
        std::cout << "Error: No history to undo.\n";
      }
    };
    command_map_["vision"]= [this](
                                std::istringstream& iss) { handle_vision_command(iss); };
    command_map_["run"]= [this](
                             std::istringstream& iss) { handle_run_command(iss, true); };
    command_map_["build_tt"]= [this](std::istringstream& iss) {
      handle_run_command(iss, false);
    };
    command_map_["load_state"]= [this](std::istringstream& iss) {
      std::string path;
      if(iss >> path) {
        if(State_io::load_state(current_state_, path)) {
          state_history_.clear();
          std::cout << "State loaded from " << path << "\n";
        } else {
          std::cout << "Failed to load state.\n";
        }
      }
    };
    command_map_["store_state"]= [this](std::istringstream& iss) {
      std::string path;
      if(iss >> path) {
        if(State_io::save_state(current_state_, path)) {
          std::cout << "State saved to " << path << "\n";
        } else {
          std::cout << "Failed to save state.\n";
        }
      }
    };
    // 預先計算與經驗傳承：RAM TT 存取指令
    command_map_["load_tt"]= [this](std::istringstream& iss) {
      std::string path;
      if(iss >> path) {
        if(engine_.load_tt_from_disk(path)) {
          std::cout << "RAM TT loaded successfully from " << path << ".\n";
        }
      } else {
        std::cout << "Usage: load_tt <filename>\n";
      }
    };
    command_map_["store_tt"]= [this](std::istringstream& iss) {
      std::string path;
      if(iss >> path) {
        if(engine_.save_tt_to_disk(path)) {
          std::cout << "RAM TT saved successfully to " << path << ".\n";
        }
      } else {
        std::cout << "Usage: store_tt <filename>\n";
      }
    };
  }
  void handle_vision_command(std::istringstream& iss) {
    bool repeat_mode= false;
    std::string param;
    if(iss >> param && param == "-r") { repeat_mode= true; }
    std::vector<int> detected_state= capture_and_read_board(repeat_mode);
    if(detected_state.empty()) {
      std::cout << "Vision capture aborted or failed.\n";
      return;
    }
    std::vector<int> new_edges;
    for(size_t i= 0; i < detected_state.size(); ++i) {
      if(detected_state[i] == 1 && !game_logic::test_bit(current_state_.edges, i)) {
        new_edges.push_back(i);
      }
    }
    std::cout << "Detected Board State: [ ";
    for(size_t i= 0; i < detected_state.size(); ++i) {
      std::cout << detected_state[i] << (i == detected_state.size() - 1 ? "" : ", ");
    }
    std::cout << " ]\n";
    if(new_edges.empty()) {
      std::cout << "No new edges detected compared to current state.\n";
    } else {
      std::cout << "Found " << new_edges.size() << " new edges: ";
      for(int e: new_edges) std::cout << e << " ";
      std::cout << "\n";
      char const* confirm_input= rx_.input("Apply these edges? (y/n): ");
      if(confirm_input != nullptr) {
        std::string confirm_str{ confirm_input };
        if(confirm_str == "y" || confirm_str == "Y") {
          state_history_.push_back(current_state_);
          for(int e: new_edges) {
            game_logic::make_move(current_state_, e);
            std::cout << "Edge " << e << " set.\n";
          }
          std::cout << "All detected edges applied.\n\n";
          game_logic::print_board(current_state_);
        } else {
          std::cout << "Operation aborted.\n";
        }
      }
    }
  }
  void handle_run_command(std::istringstream& iss, bool print_best_move) {
    std::string param;
    int time_limit= 10;
    if(iss >> param) {
      int parsed_time= parse_flexible_param(param, "time");
      if(parsed_time > 0) time_limit= parsed_time;
    }
    std::cout << "Starting Iterative Deepening for " << time_limit << " seconds...\n";
    engine_.set_time_limit(time_limit);
    ai_global::Search_result best_result;
    edge_t moves= game_logic::get_legal_moves(current_state_);
    int max_possible_depth= game_logic::get_edge_num(moves);
    auto start_time= std::chrono::steady_clock::now();
    try {
      for(int d= ITER_DEEP_BASE; d <= max_possible_depth; ++d) {
        std::cout << "Searching Depth: " << d << " ... ";
        best_result= engine_.get_search_result(current_state_, d, false);
        auto elapsed= std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start_time)
                          .count();
        std::cout << "Done. (Best Move: " << best_result.best_move
                  << ", Score: " << best_result.best_score << ", Time: " << elapsed
                  << "ms)\n";
        if(best_result.best_score == INF || best_result.best_score == -INF) {
          std::cout << "Terminal state proven, stopping early.\n";
          break;
        }
      }
    } catch(const Timeout_exception& e) {
      std::cout << "\n[TIMEOUT] Time is up! Halting search.\n";
    }
    engine_.clear_time_limit();
    if(print_best_move && best_result.best_move != -1) {
      std::cout << "\n=== FINAL RESULT ===\n";
      std::cout << "Best Move: " << best_result.best_move << "\n";
      std::cout << "Best Score: " << best_result.best_score << "\n";
      std::cout << "Best Path: ";
      for(int m: best_result.best_path) std::cout << m << " ";
      std::cout << "\n====================\n\n";
      Board_vision::point_coord local_pt=
          vision_.get_edge_midpoint(best_result.best_move);
      bool can_click_screen= (local_pt.x != -1);
      std::string prompt_str= can_click_screen
                                  ? "Auto-apply best move and click on screen? (y/n): "
                                  : "Auto-apply best move to internal state? (y/n): ";
      char const* confirm_input= rx_.input(prompt_str.c_str());
      if(confirm_input != nullptr) {
        std::string confirm_str{ confirm_input };
        if(confirm_str == "y" || confirm_str == "Y") {
          state_history_.push_back(current_state_);
          game_logic::make_move(current_state_, best_result.best_move);
          if(can_click_screen) {
            int global_x= local_pt.x + screen_offset_x_;
            int global_y= local_pt.y + screen_offset_y_;
            std::string click_cmd= "xdotool mousemove " + std::to_string(global_x) + " " +
                                   std::to_string(global_y) +
                                   " click 1 mousemove_relative -- -100 -100";
            std::system(click_cmd.c_str());
            std::cout << "Physical mouse click simulated at (" << global_x << ", "
                      << global_y << ").\n";
          } else {
            std::cout << "Edge " << best_result.best_move
                      << " set automatically in internal state.\n";
          }
          std::cout << "\n";
          game_logic::print_board(current_state_);
        }
      }
    } else if(!print_best_move) {
      std::cout << "\nTT building complete.\n";
    }
  }
  std::vector<int> capture_and_read_board(bool repeat_mode) {
    std::string geom_file= ".board_geometry.txt";
    std::string geometry;
    if(repeat_mode) {
      std::ifstream in(geom_file);
      if(!(in >> geometry)) {
        std::cerr
            << "Error: Cannot find previous geometry. Run 'vision' without -r first.\n";
        return {};
      }
      std::cout << ">>> Re-capturing previous area: " << geometry << "\n";
    } else {
      std::cout << ">>> Please select the board area with your mouse...\n";
      if(std::system(("slop -f '%wx%h+%x+%y' > " + geom_file).c_str()) != 0) {
        return {};
      }
      std::ifstream in(geom_file);
      in >> geometry;
    }
    size_t plus1= geometry.find('+');
    if(plus1 != std::string::npos) {
      size_t plus2= geometry.find('+', plus1 + 1);
      if(plus2 != std::string::npos) {
        screen_offset_x_= std::stoi(geometry.substr(plus1 + 1, plus2 - plus1 - 1));
        screen_offset_y_= std::stoi(geometry.substr(plus2 + 1));
      }
    }
    std::string cmd= "import -window root -crop " + geometry + " tmp_board.png";
    if(std::system(cmd.c_str()) != 0) {
      std::cerr << "Error: Screenshot failed.\n";
      return {};
    }
    return vision_.get_board_state("tmp_board.png");
  }
  void print_help() {
    std::cout
        << "\n=== Dots & Boxes Command Line Server ===\n"
        << "  help                        - Show this message\n"
        << "  print                       - Print current board state\n"
        << "  set_edge <idx>              - Draw an edge\n"
        << "  undo_edge                   - Undo the last move\n"
        << "  vision [-r]                 - Auto-detect board using screenshot\n"
        << "  run [time]                  - Run AI search\n"
        << "  build_tt [time]             - Build RAM TT without printing best move\n"
        << "  load_state <path>           - Load board from JSON\n"
        << "  store_state <path>          - Save board to JSON\n"
        << "  load_tt <path>              - Load pre-calculated RAM TT from disk\n"
        << "  store_tt <path>             - Save current RAM TT to disk\n"
        << "  exit / quit                 - Terminate server\n"
        << "========================================\n\n";
  }
};
int main() {
  Server_app app;
  app.run();
  return 0;
}
