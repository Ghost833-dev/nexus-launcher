#pragma once

#include "nexus/models/InstanceConfig.h"
#include "nexus/models/LaunchProfile.h"
#include <filesystem>
#include <string>
#include <vector>

namespace nexus::core {

class GameLauncher {
public:
  static void extract_natives(const LaunchProfile &profile,
                              const std::filesystem::path &natives_dir);

  static std::vector<std::string> build_command(const LaunchProfile &profile,
                                                const PlayerProfile &player,
                                                const LaunchSettings &settings,
                                                const std::filesystem::path &meta_dir,
                                                const std::filesystem::path &natives_dir);

  static void launch(const LaunchProfile &profile,
                     const PlayerProfile &player,
                     const LaunchSettings &settings,
                     const std::filesystem::path &meta_dir);
};

} // namespace nexus::core

