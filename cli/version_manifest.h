#pragma once

#include <string>
#include <vector>

struct VersionEntry {
  std::string id;
  std::string type;
  std::string url;
};

struct VersionManifest{
  std::string latest_release;
  std::string latest_snapshot;
  std::vector<VersionEntry> versions;
};

VersionManifest fetch_version_manifest();
