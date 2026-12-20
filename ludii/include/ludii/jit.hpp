#pragma once
#include "hla_dnb/jit/jit.hpp"
#include "ludii/client.hpp"
#include "ludii/protocol.hpp"
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <sys/file.h>
#include <unistd.h>
#include <vector>
#ifndef PROJECT_ROOT_DIR
#define PROJECT_ROOT_DIR "."
#endif
#ifndef HLA_DNB_BUILD_DIR
#define HLA_DNB_BUILD_DIR "./build"
#endif
#ifndef HLA_DNB_COMPILED_BOARD_H
#define HLA_DNB_COMPILED_BOARD_H HLA_DNB_BOARD_H
#endif
#ifndef HLA_DNB_COMPILED_BOARD_W
#define HLA_DNB_COMPILED_BOARD_W HLA_DNB_BOARD_W
#endif
#ifndef HLA_DNB_LUDII_AI_NAME
#define HLA_DNB_LUDII_AI_NAME "Negamax_tt_sd2"
#endif
#ifndef HLA_DNB_LUDII_TT_SIZE
#define HLA_DNB_LUDII_TT_SIZE (1 << 24)
#endif
namespace hla_dnb::ludii {
struct Ludii_build_config {
  int height;
  int width;
  std::string ai_class;
  int tt_size;
};
inline std::string format_tt_tag(int tt_size) {
  if(tt_size == 0) return "tt0";
  if(tt_size > 0 && (tt_size & (tt_size - 1)) == 0) {
    int log2_val= 0;
    int v= tt_size;
    while(v > 1) {
      v>>= 1;
      ++log2_val;
    }
    return "tt" + std::to_string(log2_val);
  }
  return "raw" + std::to_string(tt_size);
}
inline std::string make_config_key(const Ludii_build_config& cfg) {
  return std::format(
      "{}x{}_{}_{}", cfg.height, cfg.width, cfg.ai_class, format_tt_tag(cfg.tt_size));
}
inline Ludii_build_config current_compiled_config() {
  return Ludii_build_config{
    HLA_DNB_COMPILED_BOARD_H,
    HLA_DNB_COMPILED_BOARD_W,
    std::string(HLA_DNB_LUDII_AI_NAME),
    HLA_DNB_LUDII_TT_SIZE,
  };
}
inline bool configs_match(const Ludii_build_config& a, const Ludii_build_config& b) {
  return a.height == b.height && a.width == b.width && a.ai_class == b.ai_class &&
         a.tt_size == b.tt_size;
}
// Dimension-agnostic legal edge counter so a 3x3 binary can probe a 4x4 or 5x5 Ludii game.
inline int count_legal_entries_raw(const std::string& resp) {
  std::istringstream iss(resp);
  std::string line;
  int count= 0;
  while(std::getline(iss, line)) {
    if(line.empty()) continue;
    if(line.rfind("legal", 0) == 0) continue;
    const size_t dash_pos= line.find('-');
    if(dash_pos == std::string::npos) continue;
    if(line.find("to=", dash_pos) == std::string::npos) continue;
    ++count;
  }
  return count;
}
inline bool probe_board_dimensions(int ludii_port, int& out_h, int& out_w) {
  Ludii_client probe_client(ludii_port);
  if(!probe_client.init_reply_listener()) { return false; }
  const std::string legal_resp= probe_client.send_command("legal");
  if(legal_resp.empty()) {
    std::cerr << "[Ludii_jit] Failed to probe 'legal' from Ludii on port " << ludii_port
              << ".\n";
    return false;
  }
  const int total_edges= count_legal_entries_raw(legal_resp);
  if(!Ludii_protocol::infer_square_board_from_edges(total_edges, out_h, out_w)) {
    std::cerr << "[Ludii_jit] Cannot infer square HxW from " << total_edges
              << " legal edges. Please pass -H and -W explicitly.\n";
    return false;
  }
  std::cout << "[Ludii_jit] Auto-detected board size: " << out_h << "x" << out_w << " ("
            << total_edges << " edges)\n";
  return true;
}
inline std::vector<std::string> read_proc_cmdline() {
  std::vector<std::string> args;
  std::ifstream ifs("/proc/self/cmdline", std::ios::binary);
  if(!ifs) return args;
  std::string content(
      (std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
  size_t start= 0;
  for(size_t i= 0; i < content.size(); ++i) {
    if(content[i] == '\0') {
      if(i > start) args.emplace_back(content.substr(start, i - start));
      start= i + 1;
    }
  }
  return args;
}
inline std::filesystem::file_time_type get_latest_source_mtime() {
  namespace fs= std::filesystem;
  fs::file_time_type latest= fs::file_time_type::min();
  std::error_code ec;
  const fs::path root= ::hla_dnb::jit::resolve_project_root();
  auto update_file= [&](const fs::path& p) {
    const auto t= fs::last_write_time(p, ec);
    if(!ec && t > latest) latest= t;
  };
  auto scan_dir= [&](const fs::path& dir) {
    if(!fs::exists(dir, ec)) return;
    for(const auto& entry: fs::recursive_directory_iterator(
            dir, fs::directory_options::skip_permission_denied, ec)) {
      if(entry.is_regular_file(ec)) update_file(entry.path());
    }
  };
  update_file(root / "CMakeLists.txt");
  update_file(root / "hla_dnb" / "CMakeLists.txt");
  scan_dir(root / "ludii");
  scan_dir(root / "source");
  scan_dir(root / "hla_dnb" / "include");
  scan_dir(root / "hla_dnb" / "source");
  return latest;
}
inline bool has_valid_cache_manifest(const std::filesystem::path& cache_dir) {
  namespace fs= std::filesystem;
  const fs::path manifest_path= cache_dir / "build_manifest.txt";
  std::ifstream ifs(manifest_path);
  if(!ifs) return false;
  std::string line;
  while(std::getline(ifs, line)) {
    if(line == "CACHE_VERSION=2") return true;
  }
  return false;
}
inline bool is_cache_fresh(
    const std::filesystem::path& cache_dir, const std::filesystem::path& cached_bin) {
  namespace fs= std::filesystem;
  std::error_code ec;
  if(!fs::exists(cached_bin, ec) || ::access(cached_bin.c_str(), X_OK) != 0) {
    return false;
  }
  if(!has_valid_cache_manifest(cache_dir)) return false;
  const auto bin_mtime= fs::last_write_time(cached_bin, ec);
  if(ec) return false;
  const auto src_mtime= get_latest_source_mtime();
  return bin_mtime >= src_mtime;
}
[[noreturn]] inline void exec_binary(
    const std::filesystem::path& bin_path, const std::vector<std::string>& raw_argv) {
  ::setenv("HLA_DNB_LUDII_REEXEC", "1", 1);
  std::vector<std::string> args= raw_argv.empty() ? read_proc_cmdline() : raw_argv;
  if(args.empty()) {
    std::cerr << "[Ludii_jit] FATAL: Empty argv for execv.\n";
    std::exit(EXIT_FAILURE);
  }
  args[0]= bin_path.string();
  std::vector<char*> c_argv;
  c_argv.reserve(args.size() + 1);
  for(auto& s: args) { c_argv.push_back(s.data()); }
  c_argv.push_back(nullptr);
  ::execv(bin_path.c_str(), c_argv.data());
  std::cerr << "[Ludii_jit] execv('" << args[0] << "') failed: " << std::strerror(errno)
            << "\n";
  std::exit(EXIT_FAILURE);
}
inline void ensure_compiled_and_switch(
    const Ludii_build_config& target, const std::vector<std::string>& raw_argv= {}) {
  namespace fs= std::filesystem;
  const Ludii_build_config current= current_compiled_config();
  if(configs_match(current, target)) { return; }
  const char* reexec_env= std::getenv("HLA_DNB_LUDII_REEXEC");
  if(reexec_env != nullptr && std::string(reexec_env) == "1") {
    std::cerr << "[Ludii_jit] FATAL: Binary config (" << make_config_key(current)
              << ") still mismatches target (" << make_config_key(target)
              << ") after re-exec. Aborting to prevent infinite rebuild loop.\n";
    std::exit(EXIT_FAILURE);
  }
  const fs::path project_root= ::hla_dnb::jit::resolve_project_root();
  fs::path build_dir(HLA_DNB_BUILD_DIR);
  if(!build_dir.is_absolute()) build_dir= project_root / build_dir;
  const fs::path cpm_cache_dir= project_root / ".cpm_cache";
  const std::string key= make_config_key(target);
  const fs::path cache_dir= build_dir / "jit" / key;
  const fs::path cached_bin= cache_dir / "hla_dnb";
  if(is_cache_fresh(cache_dir, cached_bin)) {
    std::cout << "[Ludii_jit] Cache hit: " << cached_bin << " (switching via execv)\n";
    exec_binary(cached_bin, raw_argv);
  }
  std::error_code ec;
  fs::create_directories(build_dir, ec);
  const fs::path lock_path= build_dir / ".ludii_jit.lock";
  const int lock_fd= ::open(lock_path.c_str(), O_CREAT | O_RDWR, 0666);
  if(lock_fd < 0) {
    std::cerr << "[Ludii_jit] FATAL: Failed to open lock file " << lock_path << ": "
              << std::strerror(errno) << "\n";
    std::exit(EXIT_FAILURE);
  }
  if(::flock(lock_fd, LOCK_EX) != 0) {
    std::cerr << "[Ludii_jit] FATAL: flock failed: " << std::strerror(errno) << "\n";
    ::close(lock_fd);
    std::exit(EXIT_FAILURE);
  }
  // Re-check cache after acquiring lock in case a sibling process finished building it.
  if(is_cache_fresh(cache_dir, cached_bin)) {
    ::flock(lock_fd, LOCK_UN);
    ::close(lock_fd);
    std::cout << "[Ludii_jit] Cache hit after lock: " << cached_bin
              << " (switching via execv)\n";
    exec_binary(cached_bin, raw_argv);
  }
  if(fs::exists(cached_bin, ec)) {
    std::cout << "[Ludii_jit] Stale cache detected for '" << key << "'; rebuilding...\n";
  } else {
    std::cout << "[Ludii_jit] Cache miss for '" << key << "' (current: '"
              << make_config_key(current) << "'). Rebuilding in " << build_dir << "...\n";
  }
  const std::string cmake_cfg= std::format(
      "cmake -S \"{}\" -B \"{}\" -G Ninja -DHLA_DNB_BOARD_H={} -DHLA_DNB_BOARD_W={} "
      "-DHLA_DNB_LUDII_AI_CLASS={} -DHLA_DNB_LUDII_TT_SIZE={} -DCPM_SOURCE_CACHE=\"{}\" "
      "-DBUILD_LUDII=ON",
      project_root.string(), build_dir.string(), target.height, target.width,
      target.ai_class, target.tt_size, cpm_cache_dir.string());
  const std::string cmake_build=
      std::format("cmake --build \"{}\" --target hla_dnb", build_dir.string());
  if(std::system(cmake_cfg.c_str()) != 0) {
    std::cerr << "[Ludii_jit] FATAL: CMake configure failed.\n";
    ::flock(lock_fd, LOCK_UN);
    ::close(lock_fd);
    std::exit(EXIT_FAILURE);
  }
  if(std::system(cmake_build.c_str()) != 0) {
    std::cerr << "[Ludii_jit] FATAL: CMake build failed.\n";
    ::flock(lock_fd, LOCK_UN);
    ::close(lock_fd);
    std::exit(EXIT_FAILURE);
  }
  fs::create_directories(cache_dir, ec);
  const fs::path built_bin= build_dir / "bin" / "hla_dnb";
  const fs::path tmp_bin= cache_dir / std::format("hla_dnb.tmp.{}", ::getpid());
  fs::copy_file(built_bin, tmp_bin, fs::copy_options::overwrite_existing, ec);
  if(ec) {
    std::cerr << "[Ludii_jit] FATAL: Failed to copy built binary to cache: "
              << ec.message() << "\n";
    ::flock(lock_fd, LOCK_UN);
    ::close(lock_fd);
    std::exit(EXIT_FAILURE);
  }
  fs::permissions(tmp_bin,
      fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec |
          fs::perms::others_read | fs::perms::others_exec,
      fs::perm_options::replace, ec);
  fs::rename(tmp_bin, cached_bin, ec);
  if(ec) {
    std::cerr << "[Ludii_jit] FATAL: Failed to finalize cached binary: " << ec.message()
              << "\n";
    ::flock(lock_fd, LOCK_UN);
    ::close(lock_fd);
    std::exit(EXIT_FAILURE);
  }
  const fs::path built_manifest= build_dir / "build_manifest.txt";
  if(fs::exists(built_manifest)) {
    fs::copy_file(built_manifest, cache_dir / "build_manifest.txt",
        fs::copy_options::overwrite_existing, ec);
  }
  ::flock(lock_fd, LOCK_UN);
  ::close(lock_fd);
  std::cout << "[Ludii_jit] Archived to " << cached_bin << ". Switching via execv...\n";
  exec_binary(cached_bin, raw_argv);
}
} // namespace hla_dnb::ludii
