#include "nexus/NexusClient.h"
#include "nexus/core/GameLauncher.h"
#include "nexus/core/JavaManager.h"
#include "nexus/loaders/ForgeLoader.h"
#include "nexus/loaders/VanillaLoader.h"
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <unordered_map>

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

  fs::path settings_file = data_dir_ / "settings.json";
  if (!fs::exists(settings_file)) {
    save_settings(LaunchSettings{});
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

LaunchSettings NexusClient::load_settings() const {
  LaunchSettings settings;
  fs::path settings_file = data_dir_ / "settings.json";
  if (!fs::exists(settings_file)) {
    return settings;
  }

  try {
    std::ifstream in(settings_file);
    json j = json::parse(in);
    settings.max_ram_mb = j.value("max_ram_mb", settings.max_ram_mb);
    settings.java_path = j.value("java_path", settings.java_path);
    settings.game_dir = j.value("game_dir", settings.game_dir);
  } catch (...) {
  }
  return settings;
}

void NexusClient::save_settings(const LaunchSettings &settings) const {
  json j = {
      {"max_ram_mb", settings.max_ram_mb},
      {"java_path", settings.java_path},
      {"game_dir", settings.game_dir}
  };

  std::ofstream out(data_dir_ / "settings.json");
  out << j.dump(2);
}

std::vector<VersionItem> NexusClient::fetch_available_versions(bool include_snapshots) {
  auto manifest = loaders::VanillaLoader::fetch_manifest(meta_dir_);

  std::unordered_map<std::string, loaders::ForgeVersionEntry> forge_by_mc;
  try {
    auto forge_entries = loaders::ForgeLoader::fetch_versions(meta_dir_);
    for (auto &fe : forge_entries) {
      auto it = forge_by_mc.find(fe.mc_version);
      if (it == forge_by_mc.end() || fe.is_recommended) {
        forge_by_mc[fe.mc_version] = std::move(fe);
      }
    }
  } catch (...) {
  }

  std::vector<VersionItem> items;

  for (const auto &v : manifest.versions) {
    if (!include_snapshots && v.type != "release") {
      continue;
    }

    VersionItem vanilla_item;
    vanilla_item.id = v.id;
    vanilla_item.display_name = (v.type == "release" ? "Release " : "Snapshot ") + v.id;
    vanilla_item.mc_version = v.id;
    vanilla_item.loader = LoaderType::Vanilla;
    vanilla_item.is_installed = is_version_installed(v.id);
    items.push_back(std::move(vanilla_item));

    auto forge_it = forge_by_mc.find(v.id);
    if (forge_it != forge_by_mc.end()) {
      const auto &fe = forge_it->second;
      VersionItem forge_item;
      forge_item.id = fe.full_id;
      forge_item.display_name = "Forge " + fe.mc_version + " (" + fe.forge_version + ")";
      forge_item.mc_version = fe.mc_version;
      forge_item.loader_version = fe.forge_version;
      forge_item.loader = LoaderType::Forge;
      forge_item.is_installed = is_version_installed(fe.full_id);
      items.push_back(std::move(forge_item));
    }
  }

  return items;
}

bool NexusClient::is_version_installed(const std::string &version_id) const {
  fs::path version_dir = meta_dir_ / "versions" / version_id;
  return fs::exists(version_dir / (version_id + ".jar")) ||
         fs::exists(version_dir / (version_id + ".json"));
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
  LaunchProfile launch_profile;

  if (version.loader == LoaderType::Vanilla) {
    launch_profile = loaders::VanillaLoader::install_version(
        version.mc_version, meta_dir_, on_progress);
  } else if (version.loader == LoaderType::Forge) {
    launch_profile = loaders::ForgeLoader::install_version(
        version.mc_version, version.loader_version, meta_dir_,
        settings.java_path, on_progress);
  } else {
    throw std::runtime_error("Selected mod loader is not implemented yet");
  }

  LaunchSettings saved = load_settings();
  LaunchSettings effective_settings = settings;
  if (effective_settings.max_ram_mb == 4096 && saved.max_ram_mb != 4096) {
    effective_settings.max_ram_mb = saved.max_ram_mb;
  }
  if ((effective_settings.java_path.empty() || effective_settings.java_path == "java") &&
      !saved.java_path.empty() && saved.java_path != "java") {
    effective_settings.java_path = saved.java_path;
  }

  if (effective_settings.game_dir.empty()) {
    effective_settings.game_dir = get_instance_dir(version.id).string();
  }

  if (effective_settings.java_path.empty() ||
      effective_settings.java_path == "java" ||
      effective_settings.java_path == "javaw") {
    int req_java =
        core::JavaManager::get_required_java_version(version.mc_version);
#if defined(_WIN32)
    effective_settings.java_path =
        core::JavaManager::ensure_java(req_java, meta_dir_, true, on_progress);
#else
    effective_settings.java_path =
        core::JavaManager::ensure_java(req_java, meta_dir_, false, on_progress);
#endif
  }

  if (on_progress) {
    on_progress(100, 100, "Launching " + version.display_name + "...");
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

