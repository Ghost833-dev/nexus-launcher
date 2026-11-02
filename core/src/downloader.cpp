#include <filesystem>
#include <fstream>
#include <ios>
#include <nexus/downloader.h>
#include <nexus/http_client.h>
#include <nexus/version_manifest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;

namespace nexus {

std::string download_version_manifest(const std::string &id,
                                      const std::string &game_dir) {
  auto manifest = fetch_version_manifest();

  const VersionEntry *entry = nullptr;
  for (const auto &v : manifest.versions) {
    if (v.id == id) {
      entry = &v;
      break;
    }
  }
  if (!entry) {
    throw std::runtime_error("Version not found: " + id);  
  }

  std::string raw = http::get(entry->url);

  try {
    auto j = nlohmann::json::parse(raw);
    auto it = j.find("id");
    if (it == j.end() || *it != id) {
      throw std::runtime_error("Manifest id mismatch");
    }
  } catch (const nlohmann::json::exception &e) {
    throw std::runtime_error(std::string("Invalid JSON from Mojang: ") + e.what());
  }

  fs::path out_dir = fs::path(game_dir) / "versions" / id;
  fs::create_directories(out_dir);

  fs::path out_file = out_dir / (id + ".json");
  std::ofstream ofs(out_file, std::ios::binary);
  if (!ofs) {
    throw std::runtime_error("Cannot write to " + out_file.string());
  }
  ofs.write(raw.data(), static_cast<std::streamsize>(raw.size()));

  return out_file.string();
}

} // namespace nexus
