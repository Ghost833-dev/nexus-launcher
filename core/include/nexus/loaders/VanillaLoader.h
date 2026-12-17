#pragma once

#include "nexus/models/LaunchProfile.h"
#include "nexus/models/VersionManifest.h"
#include "nexus/net/DownloadManager.h"
#include <filesystem>

namespace nexus::loaders {

class VanillaLoader {
public:
  static VersionManifest fetch_manifest(const std::filesystem::path &meta_dir);

  static LaunchProfile install_version(const std::string &version_id,
                                       const std::filesystem::path &meta_dir,
                                       net::ProgressCallback on_progress = nullptr);
};

} // namespace nexus::loaders

