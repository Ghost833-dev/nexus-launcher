#include "nexus/loaders/VanillaLoader.h"
#include "nexus/core/ProfileResolver.h"
#include "nexus/net/HttpClient.h"
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {
const std::string MOJANG_MANIFEST_URL =
    std::string("https://") + "piston-meta" + ".mojang.com" + "/mc/game/version_manifest_v2.json";

const std::string RESOURCES_BASE_URL =
    std::string("https://") + "resources.download" + ".minecraft.net" + "/";
} // namespace

namespace nexus::loaders {

VersionManifest VanillaLoader::fetch_manifest(const fs::path &meta_dir) {
  fs::path cache_path = meta_dir / "version_manifest_v2.json";
  json j;

  try {
    std::string raw_json = net::HttpClient::get(MOJANG_MANIFEST_URL);
    j = json::parse(raw_json);
    fs::create_directories(meta_dir);
    std::ofstream out(cache_path);
    out << raw_json;
  } catch (...) {
    if (fs::exists(cache_path)) {
      std::ifstream in(cache_path);
      j = json::parse(in);
    } else {
      throw;
    }
  }

  VersionManifest manifest;
  if (j.contains("latest")) {
    manifest.latest_release = j["latest"].value("release", "");
    manifest.latest_snapshot = j["latest"].value("snapshot", "");
  }

  for (const auto &v : j.at("versions")) {
    manifest.versions.push_back({
        v.at("id").get<std::string>(),
        v.at("type").get<std::string>(),
        v.at("url").get<std::string>()
    });
  }

  return manifest;
}

LaunchProfile VanillaLoader::install_version(const std::string &version_id,
                                             const fs::path &meta_dir,
                                             net::ProgressCallback on_progress) {
  fs::path version_dir = meta_dir / "versions" / version_id;
  fs::path version_json_path = version_dir / (version_id + ".json");

  if (!fs::exists(version_json_path)) {
    if (on_progress) on_progress(0, 100, "Fetching manifest for " + version_id);
    auto manifest = fetch_manifest(meta_dir);

    std::string version_url;
    for (const auto &entry : manifest.versions) {
      if (entry.id == version_id) {
        version_url = entry.url;
        break;
      }
    }
    if (version_url.empty()) {
      throw std::runtime_error("Version not found in Mojang manifest: " + version_id);
    }

    net::HttpClient::download_file(version_url, version_json_path);
  }

  std::ifstream in(version_json_path);
  json version_json = json::parse(in);

  std::vector<net::DownloadTask> tasks;
  LaunchProfile profile = core::ProfileResolver::resolve_vanilla(version_json, meta_dir, tasks);

  if (version_json.contains("assetIndex")) {
    const auto &ai = version_json["assetIndex"];
    std::string index_id = ai.at("id").get<std::string>();
    fs::path index_path = meta_dir / "assets" / "indexes" / (index_id + ".json");

    if (!net::DownloadManager::verify_sha1(index_path, ai.value("sha1", ""))) {
      net::HttpClient::download_file(ai.at("url").get<std::string>(), index_path);
    }

    std::ifstream idx_in(index_path);
    json index_json = json::parse(idx_in);

    if (index_json.contains("objects")) {
      for (const auto &[obj_name, obj_data] : index_json["objects"].items()) {
        std::string hash = obj_data.at("hash").get<std::string>();
        std::string prefix = hash.substr(0, 2);
        fs::path dest = meta_dir / "assets" / "objects" / prefix / hash;
        std::string url = std::string(RESOURCES_BASE_URL) + prefix + "/" + hash;

        tasks.push_back({url, dest, hash, obj_name});
      }
    }
  }

  net::DownloadManager::download_all(tasks, on_progress, 8);

  return profile;
}

} // namespace nexus::loaders

