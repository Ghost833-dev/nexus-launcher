#pragma once
#include <string>

namespace http {

struct CurlGlobal {
  CurlGlobal();
  ~CurlGlobal();
};

std::string get(const std::string &url);
} // namespace http
