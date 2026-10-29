#include "http_client.h"
#include <cstddef>

namespace http {

size_t write_cb(void *contents, size_t size, size_t nmemb, std::string *out) {
  out->append(static_cast<char *>(contents), size * nmemb);
  return size * nmemb;
}
} // namespace http
