#include "nexus/loaders/ForgeLoader.h"
#include "nexus/core/JavaManager.h"
#include "nexus/core/ProfileResolver.h"
#include "nexus/loaders/VanillaLoader.h"
#include "nexus/net/HttpClient.h"
#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <zip.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

const std::string FORGE_PROMOS_URL =
    std::string("https://") + "files.minecraftforge.net" +
    "/net/minecraftforge/forge/promotions_slim.json";

const std::string FORGE_MAVEN_URL =
    std::string("https://") + "maven.minecraftforge.net" +
    "/net/minecraftforge/forge/";

bool extract_legacy_forge_installer(const fs::path &installer_jar,
                                    const fs::path &meta_dir,
                                    const std::string &expected_profile_id) {
  int err = 0;
  zip_t *archive = zip_open(installer_jar.string().c_str(), ZIP_RDONLY, &err);
  if (!archive)
    return false;

  std::string install_profile_str;
  zip_int64_t idx = zip_name_locate(archive, "install_profile.json", 0);
  if (idx < 0) {
    zip_close(archive);
    return false;
  }

  zip_file_t *zf = zip_fopen_index(archive, idx, 0);
  if (zf) {
    char buf[8192];
    zip_int64_t n = 0;
    while ((n = zip_fread(zf, buf, sizeof(buf))) > 0) {
      install_profile_str.append(buf, static_cast<size_t>(n));
    }
    zip_fclose(zf);
  }

  json ip_json = json::parse(install_profile_str);
  if (!ip_json.contains("versionInfo") || !ip_json.contains("install")) {
    zip_close(archive);
    return false;
  }

  json version_info = ip_json["versionInfo"];
  version_info["id"] = expected_profile_id;
  fs::path forge_dir = meta_dir / "versions" / expected_profile_id;
  fs::create_directories(forge_dir);
  std::ofstream out_json(forge_dir / (expected_profile_id + ".json"));
  out_json << version_info.dump(2);

  std::string file_path_in_zip = ip_json["install"].value("filePath", "");
  std::string maven_coord = ip_json["install"].value("path", "");

  if (!file_path_in_zip.empty() && !maven_coord.empty()) {
    std::string rel_lib_path =
        nexus::core::ProfileResolver::maven_to_path(maven_coord);
    fs::path dest_jar = meta_dir / "libraries" / rel_lib_path;
    fs::create_directories(dest_jar.parent_path());

    zip_int64_t jar_idx = zip_name_locate(archive, file_path_in_zip.c_str(), 0);
    if (jar_idx >= 0) {
      zip_file_t *jzf = zip_fopen_index(archive, jar_idx, 0);
      if (jzf) {
        std::ofstream jar_out(dest_jar, std::ios::binary);
        char buf[8192];
        zip_int64_t n = 0;
        while ((n = zip_fread(jzf, buf, sizeof(buf))) > 0) {
          jar_out.write(buf, n);
        }
        zip_fclose(jzf);
      }
    }
  }

  zip_close(archive);
  return true;
}

void run_forge_installer(const std::string &java_bin,
                         const fs::path &installer_jar,
                         const fs::path &meta_dir) {
  fs::path work_dir = installer_jar.parent_path();

#if defined(_WIN32)
  std::string cmd = "\"" + java_bin + "\" -jar \"" + installer_jar.string() +
                    "\" --installClient \"" + meta_dir.string() + "\"";

  STARTUPINFOA si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};

  BOOL ok = CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, FALSE,
                           CREATE_NO_WINDOW, nullptr,
                           work_dir.string().c_str(), &si, &pi);
  if (!ok) {
    throw std::runtime_error("Failed to start Forge installer (Win32 err " +
                             std::to_string(GetLastError()) + ")");
  }

  WaitForSingleObject(pi.hProcess, INFINITE);
  DWORD exit_code = 1;
  GetExitCodeProcess(pi.hProcess, &exit_code);
  CloseHandle(pi.hProcess);
  CloseHandle(pi.hThread);

  if (exit_code != 0) {
    throw std::runtime_error("Forge installer exited with code " +
                             std::to_string(exit_code));
  }
#else
  pid_t pid = fork();
  if (pid < 0) {
    throw std::runtime_error("fork() failed for Forge installer");
  }
  if (pid == 0) {
    std::error_code ec;
    fs::current_path(work_dir, ec);

    std::string jar_str = installer_jar.string();
    std::string meta_str = meta_dir.string();
    std::vector<char *> argv = {const_cast<char *>(java_bin.c_str()),
                                const_cast<char *>("-jar"),
                                const_cast<char *>(jar_str.c_str()),
                                const_cast<char *>("--installClient"),
                                const_cast<char *>(meta_str.c_str()),
                                nullptr};
    execvp(argv[0], argv.data());
    _exit(127);
  }

  int status = 0;
  waitpid(pid, &status, 0);
  if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
    throw std::runtime_error("Forge installer process failed");
  }
#endif
}

} // namespace

namespace nexus::loaders {

std::vector<ForgeVersionEntry>
ForgeLoader::fetch_versions(const fs::path &meta_dir) {
  fs::path cache_path = meta_dir / "forge_promotions.json";
  json j;

  try {
    std::string raw = net::HttpClient::get(FORGE_PROMOS_URL);
    j = json::parse(raw);
    fs::create_directories(meta_dir);
    std::ofstream out(cache_path);
    out << raw;
  } catch (...) {
    if (fs::exists(cache_path)) {
      std::ifstream in(cache_path);
      j = json::parse(in);
    } else {
      throw;
    }
  }

  std::vector<ForgeVersionEntry> result;
  if (!j.contains("promos"))
    return result;

  for (const auto &[key, val] : j["promos"].items()) {
    size_t dash_pos = key.rfind('-');
    if (dash_pos == std::string::npos)
      continue;

    std::string mc_ver = key.substr(0, dash_pos);
    std::string tag = key.substr(dash_pos + 1);
    std::string forge_ver = val.get<std::string>();

    ForgeVersionEntry entry;
    entry.mc_version = mc_ver;
    entry.forge_version = forge_ver;
    entry.full_id = mc_ver + "-forge-" + forge_ver;
    entry.is_recommended = (tag == "recommended");
    result.push_back(std::move(entry));
  }

  return result;
}

LaunchProfile ForgeLoader::install_version(const std::string &mc_version,
                                           const std::string &forge_version,
                                           const fs::path &meta_dir,
                                           const std::string &java_path,
                                           net::ProgressCallback on_progress) {
  LaunchProfile vanilla_profile =
      VanillaLoader::install_version(mc_version, meta_dir, on_progress);

  std::string forge_profile_id = mc_version + "-forge-" + forge_version;
  fs::path forge_dir = meta_dir / "versions" / forge_profile_id;
  fs::path forge_json_path = forge_dir / (forge_profile_id + ".json");

  if (!fs::exists(forge_json_path)) {
    if (on_progress) {
      on_progress(0, 100, "Downloading Forge installer " + forge_version);
    }

    fs::path launcher_profiles = meta_dir / "launcher_profiles.json";
    if (!fs::exists(launcher_profiles)) {
      std::ofstream lp_out(launcher_profiles);
      lp_out << R"({"profiles":{}})";
    }

    std::string artifact = mc_version + "-" + forge_version;
    std::string installer_name = "forge-" + artifact + "-installer.jar";
    std::string url = FORGE_MAVEN_URL + artifact + "/" + installer_name;

    fs::path temp_dir = meta_dir / "temp";
    fs::create_directories(temp_dir);
    fs::path installer_path = temp_dir / installer_name;

    try {
      net::HttpClient::download_file(url, installer_path);
    } catch (const std::exception &) {
      std::string legacy_artifact = artifact + "-" + mc_version;
      std::string legacy_name = "forge-" + legacy_artifact + "-installer.jar";
      std::string legacy_url =
          FORGE_MAVEN_URL + legacy_artifact + "/" + legacy_name;
      installer_path = temp_dir / legacy_name;
      net::HttpClient::download_file(legacy_url, installer_path);
    }

    if (on_progress) {
      on_progress(50, 100, "Running Forge installer (patching client)...");
    }

    std::string java_bin = java_path;
    if (java_bin.empty() || java_bin == "java" || java_bin == "javaw") {
      int req_java = core::JavaManager::get_required_java_version(mc_version);
      java_bin =
          core::JavaManager::ensure_java(req_java, meta_dir, false, on_progress);
    }

    try {
      run_forge_installer(java_bin, installer_path, meta_dir);
    } catch (const std::exception &) {
      if (!extract_legacy_forge_installer(installer_path, meta_dir,
                                          forge_profile_id)) {
        throw;
      }
    }

    std::error_code ec;
    fs::remove(installer_path, ec);
    fs::remove(installer_path.string() + ".log", ec);

    if (!fs::exists(forge_json_path)) {
      throw std::runtime_error(
          "Forge installation finished, but profile JSON was not created: " +
          forge_json_path.string());
    }
  }

  std::ifstream in(forge_json_path);
  json forge_json = json::parse(in);

  std::vector<net::DownloadTask> extra_tasks;
  LaunchProfile merged = core::ProfileResolver::resolve_forge(
      forge_json, vanilla_profile, meta_dir, extra_tasks);

  if (!extra_tasks.empty()) {
    net::DownloadManager::download_all(extra_tasks, on_progress, 8);
  }

  return merged;
}

} // namespace nexus::loaders
