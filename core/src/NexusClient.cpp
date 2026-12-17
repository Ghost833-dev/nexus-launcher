#include "nexus/NexusClient.h"
#include "nexus/core/GameLauncher.h"
#include "nexus/loaders/VanillaLoader.h"
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace nexus {

NexusClient::NexusClient(fs::path data_dir)
    : data_dir_(std::move(data_dir)),
      meta_dir_(data_dir_ / "meta"),
      instances_dir_(data_dir_ / "instances") {
  fs::create_directories(meta_dir_);
  fs::create_directories(instances_dir_);

  fs::path profiles_file = data_dir_ / "profiles.json";
  if (!fs::exists(profiles_file)) {
    add_profile("Player");
  }
}

std::vector<PlayerProfile> NexusClient::get_profiles() const {
  std::vector<PlayerProfile> result;
  fs::path profiles_file = data_dir_ / "profiles.json";
  if (!fs::exists(profiles_file)) {
    return result;
  }

  std::ifstream in(profiles_file);
  json j = json::parse(in);
  for (const auto &item : j) {
    result.push_back({
        item.value("id", ""),
        item.value("username", "Player"),
        item.value("uuid", "00000000-0000-0000-0000-000000000000"),
        item.value("access_token", "offline")
    });
  }
  return result;
}

void NexusClient::add_profile(const std::string &username) {
  auto profiles = get_profiles();

  PlayerProfile p;
  p.id = "offline_" + std::to_string(profiles.size() + 1);
  p.username = username;
  p.uuid = "00000000-0000-0000-0000-00000000000" + std::to_string(profiles.size() + 1);
  profiles.push_back(p);

  json j = json::array();
  for (const auto &prof : profiles) {
    j.push_back({
        {"id", prof.id},
        {"username", prof.username},
        {"uuid", prof.uuid},
        {"access_token", prof.access_token}
    });
  }

  std::ofstream out(data_dir_ / "profiles.json");
  out << j.dump(2);
}

std::vector<VersionItem> NexusClient::fetch_available_versions(bool include_snapshots) {
  auto manifest = loaders::VanillaLoader::fetch_manifest(meta_dir_);
  std::vector<VersionItem> items;

  for (const auto &v : manifest.versions) {
    if (!include_snapshots && v.type != "release") {
      continue;
    }

    VersionItem item;
    item.id = v.id;
    item.display_name = "Release " + v.id;
    item.mc_version = v.id;
    item.loader = LoaderType::Vanilla;
    item.is_installed = is_version_installed(v.id);
    items.push_back(std::move(item));
  }

  return items;
}

bool NexusClient::is_version_installed(const std::string &version_id) const {
  fs::path jar_path = meta_dir_ / "versions" / version_id / (version_id + ".jar");
  return fs::exists(jar_path);
}

fs::path NexusClient::get_instance_dir(const std::string &version_id) const {
  fs::path dir = instances_dir_ / version_id;
  fs::create_directories(dir);
  return dir;
}

void NexusClient::install_and_launch(const VersionItem &version,
                                       const PlayerProfile &profile,
                                       const LaunchSettings &settings,
                                       ProgressCallback on_progress) {
  if (version.loader != LoaderType::Vanilla) {
    throw std::runtime_error("Only Vanilla loader is implemented yet");
  }

  LaunchProfile launch_profile =
      loaders::VanillaLoader::install_version(version.mc_version, meta_dir_, on_progress);

  LaunchSettings effective_settings = settings;
  if (effective_settings.game_dir.empty()) {
    effective_settings.game_dir = get_instance_dir(version.id).string();
  }

  if (on_progress) {
    on_progress(100, 100, "Launching Minecraft " + version.mc_version + "...");
  }
  core::GameLauncher::launch(launch_profile, profile, effective_settings, meta_dir_);
}

void NexusClient::import_mrpack(const fs::path &mrpack_path,
                                ProgressCallback on_progress) {
  (void)mrpack_path;
  (void)on_progress;
  throw std::runtime_error("Modrinth .mrpack importer not implemented yet");
}

} // namespace nexus

