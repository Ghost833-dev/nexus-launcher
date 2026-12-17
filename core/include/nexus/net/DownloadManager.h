#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace nexus::net {

struct DownloadTask {
  std::string url;
  std::filesystem::path destination;
  std::string expected_sha1;
  std::string display_name;
};

using ProgressCallback = std::function<void(size_t current, size_t total,
                                            const std::string &status)>;

class DownloadManager {
public:
  static std::string compute_sha1(const std::filesystem::path &file_path);
  static bool verify_sha1(const std::filesystem::path &file_path,
                          const std::string &expected_sha1);

  static void download_all(const std::vector<DownloadTask> &tasks,
                           ProgressCallback on_progress = nullptr,
                           size_t thread_count = 8);
};

} // namespace nexus::net
