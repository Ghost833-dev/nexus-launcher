#pragma once

#include "nexus/models/InstanceConfig.h"
#include "nexus/models/VersionManifest.h"
#include <cstddef>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace nexus {

class NexusClient {
public:
  using ProgressCallback = std::function<void(size_t current, size_t total,
                                              const std::string &status)>;

  explicit NexusClient(std::filesystem::path data_dir);

  std::vector<PlayerProfile> get_profiles() const;
  void add_profile(const std::string &username);

  std::vector<VersionItem> fetch_available_versions(bool include_snapshots = false);
  bool is_version_installed(const std::string &version_id) const;

  void install_and_launch(const VersionItem &version,
                          const PlayerProfile &profile,
                          const LaunchSettings &settings,
                          ProgressCallback on_progress = nullptr);

  std::filesystem::path get_instance_dir(const std::string &version_id) const;
  void import_mrpack(const std::filesystem::path &mrpack_path,
                     ProgressCallback on_progress = nullptr);
  LaunchSettings load_settings() const;
  void save_settings(const LaunchSettings &settings) const;

private:
  std::filesystem::path data_dir_;
  std::filesystem::path meta_dir_;
  std::filesystem::path instances_dir_;
};

} // namespace nexus
