#pragma once
#include <string>

namespace http {

struct CurlGlobal {
  CurlGlobal();
  ~CurlGlobal();
};

std::string get(const std::string &url);
void download_file(const std::string &url, const std::string &output_path);
} // namespace http
