#pragma once
#include <string>
// 編譯期參數運行時化
namespace hla_dnb::jit {
struct Jit_board {
  int h;
  int w;
};
struct Jit_ai {
  std::string name;
  int tt_size;
};
} // namespace hla_dnb::jit
