#pragma once

#include <string>
#include <vector>

namespace nexus {

struct Library {
  std::string name;
  std::string path;
  std::string url;
  std::string sha1;
  bool is_native = false;
};

struct LaunchProfile {
  std::string id;
  std::string main_class;
  std::string client_jar_path;
  std::string asset_index_id;
  std::vector<Library> libraries;
  std::vector<std::string> jvm_args;
  std::vector<std::string> game_args;
};

} // namespace nexus
