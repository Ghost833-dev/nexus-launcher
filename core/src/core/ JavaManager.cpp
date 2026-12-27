#include "nexus/core/JavaManager.h"
#include "nexus/net/HttpClient.h"
#include <cstdlib>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <stdexcept>
#include <vector>
#include <zip.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/stat.h>
#endif

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

std::string get_adoptium_os() {
#if defined(_WIN32)
  return "windows";
#elif defined(__APPLE__)
  return "mac";
#else
  return "linux";
#endif
}

std::string get_adoptium_arch() {
#if defined(__aarch64__) || defined(_M_ARM64)
  return "aarch64";
#else
  return "x64";
#endif
}

void extract_zip_archive(const fs::path &zip_path, const fs::path &dest_dir) {
  int err = 0;
  zip_t *archive = zip_open(zip_path.string().c_str(), ZIP_RDONLY, &err);
  if (!archive) {
    throw std::runtime_error("Failed to open Java zip archive: " + zip_path.string());
  }

  zip_int64_t num_entries = zip_get_num_entries(archive, 0);
  for (zip_int64_t i = 0; i < num_entries; ++i) {
    const char *name_cstr = zip_get_name(archive, i, 0);
    if (!name_cstr) continue;

    std::string entry_name(name_cstr);
    size_t slash_pos = entry_name.find('/');
    if (slash_pos == std::string::npos) continue;
    std::string rel_path = entry_name.substr(slash_pos + 1);
    if (rel_path.empty()) continue;

    fs::path out_path = dest_dir / rel_path;
    if (entry_name.back() == '/') {
      fs::create_directories(out_path);
      continue;
    }

    if (out_path.has_parent_path()) {
      fs::create_directories(out_path.parent_path());
    }

    zip_file_t *zf = zip_fopen_index(archive, i, 0);
    if (!zf) continue;

    std::ofstream out(out_path, std::ios::binary);
    char buf[16384];
    zip_int64_t bytes_read = 0;
    while ((bytes_read = zip_fread(zf, buf, sizeof(buf))) > 0) {
      out.write(buf, bytes_read);
    }
    zip_fclose(zf);
  }
  zip_close(archive);
}

void extract_tar_gz_archive(const fs::path &tar_path, const fs::path &dest_dir) {
  fs::create_directories(dest_dir);
  std::string cmd = "tar -xzf \"" + tar_path.string() + "\" -C \"" +
                    dest_dir.string() + "\" --strip-components=1";
  int res = std::system(cmd.c_str());
  if (res != 0) {
    throw std::runtime_error("Failed to extract Java tar.gz archive");
  }
}

} // namespace

namespace nexus::core {

int JavaManager::get_required_java_version(const std::string &mc_version) {
  std::vector<int> nums;
  std::stringstream ss(mc_version);
  std::string part;
  while (std::getline(ss, part, '.')) {
    try {
      nums.push_back(std::stoi(part));
    } catch (...) {
      break;
    }
  }

  if (nums.empty()) return 21;

  if (nums[0] >= 26) {
    return 25;
  }

  if (nums[0] == 1 && nums.size() >= 2) {
    int minor = nums[1];
    if (minor <= 16) return 8;
    if (minor == 17) return 17;
    return 21;
  }

  return 21;
}

std::string JavaManager::ensure_java(int major_version,
                                     const fs::path &meta_dir,
                                     bool gui_mode,
                                     net::ProgressCallback on_progress) {
  fs::path runtime_dir = meta_dir / "runtimes" / ("java-" + std::to_string(major_version));
#if defined(_WIN32)
  fs::path bin_path = runtime_dir / "bin" / (gui_mode ? "javaw.exe" : "java.exe");
#else
  fs::path bin_path = runtime_dir / "bin" / "java";
#endif

  if (fs::exists(bin_path)) {
    return fs::weakly_canonical(bin_path).string();
  }

  if (on_progress) {
    on_progress(0, 100, "Downloading Java " + std::to_string(major_version) + " runtime...");
  }

  std::string os = get_adoptium_os();
  std::string arch = get_adoptium_arch();

  std::string api_url =
      std::string("https://") + "api.adoptium.net" + "/v3/assets/latest/" +
      std::to_string(major_version) + "/hotspot?architecture=" + arch +
      "&image_type=jre&os=" + os + "&vendor=eclipse";

  std::string raw_json = net::HttpClient::get(api_url);
  json j = json::parse(raw_json);

  if (!j.is_array() || j.empty()) {
    api_url = std::string("https://") + "api.adoptium.net" + "/v3/assets/latest/" +
              std::to_string(major_version) + "/hotspot?architecture=" + arch +
              "&image_type=jdk&os=" + os + "&vendor=eclipse";
    raw_json = net::HttpClient::get(api_url);
    j = json::parse(raw_json);
  }

  if (!j.is_array() || j.empty()) {
    throw std::runtime_error("No Adoptium Java build found for version " +
                             std::to_string(major_version));
  }

  const auto &pkg = j[0]["binary"]["package"];
  std::string download_url = pkg.at("link").get<std::string>();
  std::string file_name = pkg.at("name").get<std::string>();
  std::string sha256 = pkg.value("checksum", "");

  fs::path temp_dir = meta_dir / "temp";
  fs::create_directories(temp_dir);
  fs::path archive_path = temp_dir / file_name;

  if (on_progress) {
    on_progress(25, 100, "Downloading " + file_name + "...");
  }
  net::HttpClient::download_file(download_url, archive_path);

  if (on_progress) {
    on_progress(75, 100, "Extracting Java " + std::to_string(major_version) + "...");
  }

  std::error_code ec;
  fs::remove_all(runtime_dir, ec);
  fs::create_directories(runtime_dir);

#if defined(_WIN32)
  extract_zip_archive(archive_path, runtime_dir);
#else
  extract_tar_gz_archive(archive_path, runtime_dir);
  fs::permissions(bin_path,
                  fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec,
                  fs::perm_options::add, ec);
#endif

  fs::remove(archive_path, ec);

  if (!fs::exists(bin_path)) {
    throw std::runtime_error("Java extracted, but executable not found: " + bin_path.string());
  }

  if (on_progress) {
    on_progress(100, 100, "Java " + std::to_string(major_version) + " ready");
  }

  return fs::weakly_canonical(bin_path).string();
}

} // namespace nexus::core

