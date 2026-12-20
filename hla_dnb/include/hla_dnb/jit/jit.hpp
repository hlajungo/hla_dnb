#pragma once
#include <filesystem>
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
inline std::filesystem::path resolve_project_root() {
  namespace fs= std::filesystem;
  std::error_code ec;
  auto is_project_root= [&](const fs::path& dir) {
    return !dir.empty() && fs::exists(dir / "CMakeLists.txt", ec) &&
           fs::exists(dir / "hla_dnb" / "CMakeLists.txt", ec);
  };
#ifdef PROJECT_ROOT_DIR
  {
    fs::path configured(PROJECT_ROOT_DIR);
    if(is_project_root(configured)) {
      fs::path canonical= fs::weakly_canonical(configured, ec);
      return ec ? configured : canonical;
    }
  }
#endif
  fs::path exe= fs::read_symlink("/proc/self/exe", ec);
  if(!ec) {
    for(fs::path dir= exe.parent_path(); !dir.empty(); dir= dir.parent_path()) {
      if(is_project_root(dir)) return dir;
      if(dir == dir.parent_path()) break;
    }
  }
  return fs::current_path(ec);
}
} // namespace hla_dnb::jit
