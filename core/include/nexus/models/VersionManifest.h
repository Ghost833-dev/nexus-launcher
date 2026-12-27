#pragma once

#include <string>
#include <vector>

namespace nexus {

enum class LoaderType { Vanilla, Fabric, Forge, NeoForge, Quilt };

struct VersionItem {
  std::string id;
  std::string display_name;
  std::string mc_version;
  std::string loader_version;
  LoaderType loader = LoaderType::Vanilla;
  bool is_installed = false;
};

struct VersionEntry {
  std::string id;
  std::string type;
  std::string url;
};

struct VersionManifest {
  std::string latest_release;
  std::string latest_snapshot;
  std::vector<VersionEntry> versions;
};

} // namespace nexus
