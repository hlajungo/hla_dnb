#pragma once
#include "Game_state.hpp"
#include "ai/Negamax_TT.hpp"
#include <algorithm>
//#include <cstdint>
#include <bitset>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>
struct Verify_config {
  bool run_report= false;
  bool run_verify= false;
  std::string file_path= "";
  int max_node= 1000;
  int min_edge= 0;
  int max_edge= NUM_EDGES;
  int seed= 42;
};
class Log_reader {
public:
  void execute(const Verify_config& config) {
    if(config.run_report) { this->print_report(config.file_path); }
    if(config.run_verify) { this->run_verify(config); }
  }
private:
  void print_report(const std::string& file_path) {
    std::ifstream in(file_path, std::ios::binary | std::ios::ate);
    if(!in.is_open()) {
      std::cerr << "[ERROR] Cannot open file: " << file_path << "\n";
      return;
    }
    std::streamsize byte_count= in.tellg();
    std::size_t node_count= byte_count / sizeof(Binary_record);
    std::cout << "========== Report ==========\n";
    std::cout << "File: " << file_path << "\n";
    std::cout << "Total byte: " << byte_count << "\n";
    std::cout << "Total node: " << node_count << "\n";
    std::cout << "============================\n";
  }
  Game_state restore_state(const Binary_record& record) {
    Game_state st;
    st.edges= record.edge_mask;
    st.relative_score= record.relative_score;
    st.current_player= record.current_player;
    return st;
  }
  void run_verify(const Verify_config& config) {
    std::ifstream in(config.file_path, std::ios::binary);
    if(!in.is_open()) {
      std::cerr << "[ERROR] Cannot open file: " << config.file_path << "\n";
      return;
    }
    std::cout << "Loading binary data...\n";
    std::vector<Binary_record> all_record;
    Binary_record temp_record;
    while(in.read(reinterpret_cast<char*>(&temp_record), sizeof(Binary_record))) {
      all_record.push_back(temp_record);
    }
    std::cout << "Filtering data...\n";
    std::vector<Binary_record> filtered_record;
    for(const Binary_record& item: all_record) {
      // 此處替換為你實際的 game_logic 呼叫
      int empty_edge_count= game_logic::get_empty_edge_num(item.edge_mask);
      //int empty_edge_count= 8; // 模擬資料，請刪除
      if(empty_edge_count >= config.min_edge && empty_edge_count <= config.max_edge) {
        filtered_record.push_back(item);
      }
    }
    std::cout << "Filtered node count: " << filtered_record.size() << "\n";
    if(filtered_record.empty()) return;
    std::mt19937 rng(config.seed);
    std::shuffle(filtered_record.begin(), filtered_record.end(), rng);
    int test_count= std::min(static_cast<int>(filtered_record.size()), config.max_node);
    std::cout << "Starting verification on " << test_count << " node...\n";
    int error_count= 0;
    auto solver= std::make_unique<Negamax_TT<>>();
    for(int i= 0; i < test_count; ++i) {
      const Binary_record& target= filtered_record[i];
      Game_state st= this->restore_state(target);
      // 執行基礎求解
      auto search_result= solver->get_search_result(st, target.depth);
      int baseline_score= search_result.best_score;
      bool is_valid= false;
      std::string bound_str;
      if(target.bound_type == static_cast<int>(Bound::EXACT)) {
        is_valid= (baseline_score == target.eval_score);
        bound_str= "EXACT";
      } else if(target.bound_type == static_cast<int>(Bound::LOWER)) {
        is_valid= (baseline_score >= target.eval_score);
        bound_str= "LOWER";
      } else if(target.bound_type == static_cast<int>(Bound::UPPER)) {
        is_valid= (baseline_score <= target.eval_score);
        bound_str= "UPPER";
      } else {
        is_valid= false;
        bound_str= "INVAILD";
      }
      if(!is_valid) {
        error_count++;
        std::cerr << "[MISMATCH] Mask: " << std::bitset<NUM_EDGES>(target.edge_mask)
                  << " | Bound: " << bound_str << " | Expected: " << target.eval_score
                  << " | Got: " << baseline_score << "\n";
        game_logic::print_board(st);
      }
    }
    std::cout << "Verification complete. Error count: " << error_count << "\n";
  }
};
