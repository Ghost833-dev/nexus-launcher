#include "http_client.h"
#include <cstddef>
#include <curl/curl.h>

namespace http {

size_t write_cb(void *contents, size_t size, size_t nmemb, std::string *out) {
  out->append(static_cast<char *>(contents), size * nmemb);
  return size * nmemb;
}

CurlGlobal::CurlGlobal() { curl_global_init(CURL_GLOBAL_DEFAULT); }
CurlGlobal::~CurlGlobal() {curl_global_cleanup(); }

} // namespace http
