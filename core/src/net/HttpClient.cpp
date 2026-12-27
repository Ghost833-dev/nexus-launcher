#include "nexus/net/HttpClient.h"
#include <curl/curl.h>
#include <fstream>
#include <memory>
#include <mutex>
#include <stdexcept>

namespace {

std::once_flag curl_init_flag;

void ensure_curl_initialized() {
  std::call_once(curl_init_flag, []() { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

size_t write_string_cb(void *contents, size_t size, size_t nmemb, std::string *out) {
  size_t total = size * nmemb;
  out->append(static_cast<char *>(contents), total);
  return total;
}

size_t write_file_cb(void *contents, size_t size, size_t nmemb, void *userp) {
  auto *out = static_cast<std::ofstream *>(userp);
  size_t total = size * nmemb;
  out->write(static_cast<char *>(contents), static_cast<std::streamsize>(total));
  return total;
}

std::string get_user_agent() {
#ifdef NEXUS_VERSION
  return std::string("NexusLauncher/") + NEXUS_VERSION;
#else
  return "NexusLauncher/1.0";
#endif
}

} // namespace

namespace nexus::net {

std::string HttpClient::get(const std::string &url) {
  ensure_curl_initialized();

  std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(),
                                                           curl_easy_cleanup);
  if (!curl) {
    throw std::runtime_error("curl_easy_init failed");
  }

  std::string response;
  std::string ua = get_user_agent();

  #ifdef _WIN32
    curl_easy_setopt(curl.get(), CURLOPT_SSL_OPTIONS, CURLSSLOPT_NATIVE_CA);
  #endif
  curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, write_string_cb);
  curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &response);
  curl_easy_setopt(curl.get(), CURLOPT_FOLLOWLOCATION, 1L);
  curl_easy_setopt(curl.get(), CURLOPT_ACCEPT_ENCODING, "");
  curl_easy_setopt(curl.get(), CURLOPT_USERAGENT, ua.c_str());
  curl_easy_setopt(curl.get(), CURLOPT_CONNECTTIMEOUT, 15L);

  CURLcode res = curl_easy_perform(curl.get());
  if (res != CURLE_OK) {
    throw std::runtime_error("CURL error for " + url + ": " + curl_easy_strerror(res));
  }

  long http_code = 0;
  curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &http_code);
  if (http_code >= 400) {
    throw std::runtime_error("HTTP " + std::to_string(http_code) + " for " + url);
  }

  return response;
}

void HttpClient::download_file(const std::string &url, const std::filesystem::path &output_path) {
  ensure_curl_initialized();

  if (output_path.has_parent_path()) {
    std::filesystem::create_directories(output_path.parent_path());
  }

  std::filesystem::path temp_path = output_path;
  temp_path += ".tmp";

  {
    std::ofstream out(temp_path, std::ios::binary);
    if (!out) {
      throw std::runtime_error("Cannot open file for writing: " + temp_path.string());
    }

    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(),curl_easy_cleanup);
    if (!curl) {
      throw std::runtime_error("curl_easy_init failed");
    }

    std::string ua = get_user_agent();
    #ifdef _WIN32
      curl_easy_setopt(curl.get(), CURLOPT_SSL_OPTIONS, CURLSSLOPT_NATIVE_CA);
    #endif
    curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, write_file_cb);
    curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &out);
    curl_easy_setopt(curl.get(), CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl.get(), CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(curl.get(), CURLOPT_USERAGENT, ua.c_str());
    curl_easy_setopt(curl.get(), CURLOPT_CONNECTTIMEOUT, 15L);

    CURLcode res = curl_easy_perform(curl.get());
    if (res != CURLE_OK) {
      out.close();
      std::filesystem::remove(temp_path);
      throw std::runtime_error("CURL error for " + url + ": " + curl_easy_strerror(res));
    }

    long http_code = 0;
    curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &http_code);
    if (http_code >= 400) {
      out.close();
      std::filesystem::remove(temp_path);
      throw std::runtime_error("HTTP " + std::to_string(http_code) + " for " + url);
    }
  }

  std::error_code ec;
  std::filesystem::remove(output_path, ec);
  std::filesystem::rename(temp_path, output_path);
}

} // namespace nexus::net
