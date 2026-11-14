#include <nexus/http_client.h>
#include <cstddef>
#include <curl/curl.h>
#include <curl/easy.h>
#include <stdexcept>
#include <string>
#include <memory>
#include <fstream>

namespace {
size_t write_cb(void *contents, size_t size, size_t nmemb, std::string *out) {
  out->append(static_cast<char *>(contents), size * nmemb);
  return size * nmemb;
}

size_t write_file_cb(void *contents, size_t size, size_t nmemb, void *userp) {
  std::ofstream *out = static_cast<std::ofstream *>(userp);
  size_t total = size * nmemb;
  out->write(static_cast<char *>(contents), total);
  return total;
}
} // namespace

namespace http {

CurlGlobal::CurlGlobal() { curl_global_init(CURL_GLOBAL_DEFAULT); }
CurlGlobal::~CurlGlobal() { curl_global_cleanup(); }

std::string user_agent = std::string("NexusLauncher/") + NEXUS_VERSION;

std::string get(const std::string &url) {
  static CurlGlobal guard;
  std::unique_ptr<CURL, void(*)(CURL*)> curl(curl_easy_init(), curl_easy_cleanup);
  if (!curl) throw std::runtime_error("curl_easy_init failed");

  std::string response;
  curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, write_cb);
  curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &response);
  curl_easy_setopt(curl.get(), CURLOPT_FOLLOWLOCATION, 1L);
  curl_easy_setopt(curl.get(), CURLOPT_USERAGENT, user_agent.c_str());

  CURLcode res = curl_easy_perform(curl.get());
  if (res != CURLE_OK) {
    throw std::runtime_error(std::string("curl: ") + curl_easy_strerror(res));
  }

  long http_code = 0;
  curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &http_code);
  if (http_code >= 400) {
    throw std::runtime_error("http " + std::to_string(http_code) + " for " + url);
  }

  return response;
}

void download_file(const std::string &url, const std::string &output_path) {
  static CurlGlobal guard;
  std::unique_ptr<CURL, void(*)(CURL*)> curl(curl_easy_init(), curl_easy_cleanup);
  if (!curl) throw std::runtime_error("curl_easy_init failed");

  std::ofstream out(output_path, std::ios::binary);
  if (!out) throw std::runtime_error("Cannot open file for writing: " + output_path);

  curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, write_file_cb);
  curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &out);
  curl_easy_setopt(curl.get(), CURLOPT_FOLLOWLOCATION, 1L);
  curl_easy_setopt(curl.get(), CURLOPT_USERAGENT, user_agent.c_str());

  CURLcode res = curl_easy_perform(curl.get());
  if (res != CURLE_OK) {
    throw std::runtime_error(std::string("curl: ") + curl_easy_strerror(res));
  }
  
  long http_code = 0;
  curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &http_code);
  if (http_code >= 400) {
    throw std::runtime_error("http " + std::to_string(http_code) + " for " + url);
  }
}
} // namespace http
