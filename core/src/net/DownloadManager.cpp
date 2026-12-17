#include "nexus/net/DownloadManager.h"
#include "nexus/net/HttpClient.h"
#include <algorithm>
#include <atomic>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <openssl/evp.h>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

namespace nexus::net {

std::string DownloadManager::compute_sha1(const fs::path &file_path) {
  std::ifstream file(file_path, std::ios::binary);
  if (!file) {
    return "";
  }

  EVP_MD_CTX *ctx = EVP_MD_CTX_new();
  if (!ctx) {
    throw std::runtime_error("Failed to create EVP_MD_CTX");
  }

  if (EVP_DigestInit_ex(ctx, EVP_sha1(), nullptr) != 1) {
    EVP_MD_CTX_free(ctx);
    throw std::runtime_error("EVP_DigestInit_ex failed");
  }

  char buffer[8192];
  while (file.read(buffer, sizeof(buffer)) || file.gcount() > 0) {
    EVP_DigestUpdate(ctx, buffer, static_cast<size_t>(file.gcount()));
  }

  unsigned char hash[EVP_MAX_MD_SIZE];
  unsigned int hash_len = 0;
  EVP_DigestFinal_ex(ctx, hash, &hash_len);
  EVP_MD_CTX_free(ctx);

  std::ostringstream oss;
  oss << std::hex << std::setfill('0');
  for (unsigned int i = 0; i < hash_len; ++i) {
    oss << std::setw(2) << static_cast<int>(hash[i]);
  }
  return oss.str();
}

bool DownloadManager::verify_sha1(const fs::path &file_path,
                                  const std::string &expected_sha1) {
  if (!fs::exists(file_path)) {
    return false;
  }
  if (expected_sha1.empty()) {
    return true;
  }

  std::string actual = compute_sha1(file_path);
  std::string expected_lower = expected_sha1;
  std::transform(expected_lower.begin(), expected_lower.end(),
                 expected_lower.begin(), ::tolower);

  return actual == expected_lower;
}

void DownloadManager::download_all(const std::vector<DownloadTask> &tasks,
                                   ProgressCallback on_progress,
                                   size_t thread_count) {
  if (tasks.empty()) {
    return;
  }

  std::vector<DownloadTask> pending_tasks;
  pending_tasks.reserve(tasks.size());

  for (const auto &task : tasks) {
    if (!verify_sha1(task.destination, task.expected_sha1)) {
      pending_tasks.push_back(task);
    }
  }

  size_t total = pending_tasks.size();
  if (total == 0) {
    if (on_progress) {
      on_progress(tasks.size(), tasks.size(), "All files verified");
    }
    return;
  }

  std::atomic<size_t> next_index{0};
  std::atomic<size_t> completed{0};
  std::mutex callback_mutex;
  std::mutex error_mutex;
  std::vector<std::string> errors;

  size_t workers_count = std::min(thread_count, total);
  std::vector<std::thread> workers;
  workers.reserve(workers_count);

  auto worker_fn = [&]() {
    while (true) {
      size_t idx = next_index.fetch_add(1);
      if (idx >= total) {
        break;
      }

      const auto &task = pending_tasks[idx];
      try {
        HttpClient::download_file(task.url, task.destination);

        if (!verify_sha1(task.destination, task.expected_sha1)) {
          fs::remove(task.destination);
          throw std::runtime_error("SHA1 mismatch after download: " + task.url);
        }

        size_t done = completed.fetch_add(1) + 1;
        if (on_progress) {
          std::lock_guard<std::mutex> lock(callback_mutex);
          std::string label = task.display_name.empty()
                                  ? task.destination.filename().string()
                                  : task.display_name;
          on_progress(done, total, label);
        }
      } catch (const std::exception &e) {
        std::lock_guard<std::mutex> lock(error_mutex);
        errors.push_back(e.what());
      }
    }
  };

  for (size_t i = 0; i < workers_count; ++i) {
    workers.emplace_back(worker_fn);
  }
  for (auto &t : workers) {
    t.join();
  }

  if (!errors.empty()) {
    throw std::runtime_error("Download failed (" +
                             std::to_string(errors.size()) +
                             " errors). First: " + errors.front());
  }
}

} // namespace nexus::net
