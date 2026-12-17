#pragma once

#include <string>

namespace nexus {

struct PlayerProfile {
  std::string id;
  std::string username;
  std::string uuid;
  std::string access_token = "offline";
};

struct LaunchSettings {
  int max_ram_mb = 4096;
  std::string java_path = "java";
  std::string game_dir;
};

} // namespace nexus

