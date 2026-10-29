#pragma once
#include <cstddef>
#include <string>

namespace http {

size_t write_cb(void *contents, size_t size, size_t nmemb, std::string *out);  

struct CurlGlobal {
  CurlGlobal();
  ~CurlGlobal();
};

std::string get(const std::string &url);
} // namespace http
