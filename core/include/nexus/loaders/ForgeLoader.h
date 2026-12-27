#pragma once

#include "nexus/models/LaunchProfile.h"
#include "nexus/net/DownloadManager.h"
#include <filesystem>
#include <string>
#include <vector>

namespace nexus::loaders {

struct ForgeVersionEntry {
  std::string mc_version;
  std::string forge_version;
  std::string full_id;
  bool is_recommended = false;
};

class ForgeLoader {
public:
  static std::vector<ForgeVersionEntry>
  fetch_versions(const std::filesystem::path &meta_dir);

  static LaunchProfile install_version(
      const std::string &mc_version, const std::string &forge_version,
      const std::filesystem::path &meta_dir, const std::string &java_path = "",
      net::ProgressCallback on_progress = nullptr);
};

} // namespace nexus::loaders
