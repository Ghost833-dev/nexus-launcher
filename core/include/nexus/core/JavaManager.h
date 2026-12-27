#pragma once

#include "nexus/net/DownloadManager.h"
#include <filesystem>
#include <string>

namespace nexus::core {

class JavaManager {
public:
  static int get_required_java_version(const std::string &mc_version);

  static std::string ensure_java(int major_version,
                                 const std::filesystem::path &meta_dir,
                                 bool gui_mode = false,
                                 net::ProgressCallback on_progress = nullptr);
};

} // namespace nexus::core
