#pragma once

#include "nexus/models/LaunchProfile.h"
#include "nexus/net/DownloadManager.h"
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace nexus::core {

class ProfileResolver {
public:
  static LaunchProfile resolve_vanilla(const nlohmann::json &version_json,
                  const std::filesystem::path &meta_dir,
                  std::vector<net::DownloadTask> &out_tasks);

  static bool is_rule_allowed(const nlohmann::json &rules_array);

  static std::string maven_to_path(const std::string &coordinate,
                                   const std::string &classifier = "");

  static LaunchProfile resolve_forge(const nlohmann::json &forge_json,
                                     const LaunchProfile &vanilla_profile,
                                     const std::filesystem::path &meta_dir,
                                     std::vector<net::DownloadTask> &tasks);
};

} // namespace nexus::core
