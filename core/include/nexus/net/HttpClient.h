#pragma once

#include <filesystem>
#include <string>

namespace nexus::net {

class HttpClient {
public:
  static std::string get(const std::string &url);
  static void download_file(const std::string &url,
                            const std::filesystem::path &output_path);
};

} // namespace nexus::net
