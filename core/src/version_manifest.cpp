#include <nexus/version_manifest.h>
#include <nexus/http_client.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

static constexpr const char *ManifestUrl =
  "https://piston-meta.mojang.com/mc/game/version_manifest_v2.json";

VersionManifest fetch_version_manifest() {
  auto raw = http::get(ManifestUrl);
  auto j = nlohmann::json::parse(raw);

  VersionManifest m;
  m.latest_release = j["latest"]["release"].get<std::string>();
  m.latest_snapshot = j["latest"]["snapshot"].get<std::string>();

  for(const auto &v : j["versions"]) {
    m.versions.push_back({
      v["id"].get<std::string>(),
      v["type"].get<std::string>(),
      v["url"].get<std::string>()
    });
  }

  return m;
}
