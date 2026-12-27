#include "nexus/core/ProfileResolver.h"
#include <algorithm>
#include <nlohmann/json.hpp>
#include <sstream>

namespace fs = std::filesystem;

namespace {

std::string current_os_name() {
#if defined(_WIN32)
  return "windows";
#elif defined(__APPLE__)
  return "osx";
#else
  return "linux";
#endif
}

std::string current_arch_name() {
#if defined(__aarch64__) || defined(_M_ARM64)
  return "arm64";
#elif defined(__x86_64__) || defined(_M_X64)
  return "x64";
#else
  return "x86";
#endif
}

} // namespace

namespace nexus::core {

bool ProfileResolver::is_rule_allowed(const nlohmann::json &rules_array) {
  if (!rules_array.is_array() || rules_array.empty()) {
    return true;
  }

  bool allowed = false;
  const std::string os_name = current_os_name();

  for (const auto &rule : rules_array) {
    std::string action = rule.value("action", "allow");
    bool match = true;

    if (rule.contains("os") && rule["os"].is_object()) {
      const auto &os = rule["os"];
      if (os.contains("name") && os["name"].get<std::string>() != os_name) {
        match = false;
      }
      if (os.contains("arch")) {
        std::string req_arch = os["arch"].get<std::string>();
        if (req_arch != current_arch_name()) {
          match = false;
        }
      }
    }

    if (rule.contains("features")) {
      match = false;
    }

    if (match) {
      allowed = (action == "allow");
    }
  }

  return allowed;
}

std::string ProfileResolver::maven_to_path(const std::string &coordinate,
                                           const std::string &classifier) {
  std::string ext = "jar";
  std::string coord = coordinate;

  auto at_pos = coord.find('@');
  if (at_pos != std::string::npos) {
    ext = coord.substr(at_pos + 1);
    coord = coord.substr(0, at_pos);
  }

  std::vector<std::string> parts;
  std::stringstream ss(coord);
  std::string item;
  while (std::getline(ss, item, ':')) {
    parts.push_back(item);
  }

  if (parts.size() < 3) {
    return "";
  }

  std::string group = parts[0];
  std::replace(group.begin(), group.end(), '.', '/');
  std::string artifact = parts[1];
  std::string version = parts[2];
  std::string cls = (parts.size() >= 4) ? parts[3] : classifier;

  std::string filename = artifact + "-" + version;
  if (!cls.empty()) {
    filename += "-" + cls;
  }
  filename += "." + ext;

  return group + "/" + artifact + "/" + version + "/" + filename;
}

LaunchProfile ProfileResolver::resolve_vanilla(const nlohmann::json &version_json,
                                 const fs::path &meta_dir,
                                 std::vector<net::DownloadTask> &out_tasks) {
  LaunchProfile profile;
  profile.id = version_json.at("id").get<std::string>();
  profile.main_class = version_json.at("mainClass").get<std::string>();

  fs::path libs_dir = meta_dir / "libraries";
  fs::path versions_dir = meta_dir / "versions" / profile.id;

  fs::path client_jar = versions_dir / (profile.id + ".jar");
  profile.client_jar_path = client_jar.string();

  if (version_json.contains("downloads") && version_json["downloads"].contains("client")) {
    const auto &client_dl = version_json["downloads"]["client"];
    out_tasks.push_back({client_dl.at("url").get<std::string>(), client_jar,
                         client_dl.value("sha1", ""), profile.id + ".jar"});
  }

  if (version_json.contains("assetIndex")) {
    profile.asset_index_id = version_json["assetIndex"].at("id").get<std::string>();
  }

  const std::string os_key = "natives-" + current_os_name();

  if (version_json.contains("libraries") && version_json["libraries"].is_array()) {
    const std::string os_name = current_os_name();
    const std::string arch_bits = (current_arch_name() == "x86") ? "32" : "64";

    for (const auto &lib : version_json["libraries"]) {
      if (lib.contains("rules") && !is_rule_allowed(lib["rules"])) {
        continue;
      }

      std::string name = lib.value("name", "");

      if (lib.contains("downloads") && lib["downloads"].contains("artifact")) {
        const auto &art = lib["downloads"]["artifact"];
        std::string rel_path = art.value("path", maven_to_path(name));
        fs::path dest = libs_dir / rel_path;

        bool is_native = (rel_path.find("natives-") != std::string::npos) ||
                         (name.find(":natives-") != std::string::npos);
        profile.libraries.push_back({name, dest.string(), art.value("url", ""),
                                     art.value("sha1", ""), is_native});

        if (art.contains("url")) {
          out_tasks.push_back({art["url"].get<std::string>(), dest,
                               art.value("sha1", ""),
                               dest.filename().string()});
        }
      }

      if (lib.contains("natives") && lib["natives"].contains(os_name)) {
        std::string classifier = lib["natives"][os_name].get<std::string>();
        size_t pos = 0;
        while ((pos = classifier.find("${arch}", pos)) != std::string::npos) {
          classifier.replace(pos, 7, arch_bits);
          pos += arch_bits.length();
        }

        if (lib.contains("downloads") &&
            lib["downloads"].contains("classifiers") &&
            lib["downloads"]["classifiers"].contains(classifier)) {
          const auto &nat = lib["downloads"]["classifiers"][classifier];
          std::string rel_path = nat.value("path", maven_to_path(name, classifier));
          fs::path dest = libs_dir / rel_path;

          profile.libraries.push_back({name + ":" + classifier, dest.string(),
                                       nat.value("url", ""),
                                       nat.value("sha1", ""), true});

          if (nat.contains("url")) {
            out_tasks.push_back({nat["url"].get<std::string>(), dest,
                                 nat.value("sha1", ""),
                                 dest.filename().string()});
          }
        }
      }
    }
  }

  if (version_json.contains("arguments")) {
    const auto &args = version_json["arguments"];
    if (args.contains("jvm") && args["jvm"].is_array()) {
      for (const auto &item : args["jvm"]) {
        if (item.is_string()) {
          profile.jvm_args.push_back(item.get<std::string>());
        } else if (item.is_object() && is_rule_allowed(item.value(
                                           "rules", nlohmann::json::array()))) {
          if (item["value"].is_string()) {
            profile.jvm_args.push_back(item["value"].get<std::string>());
          } else if (item["value"].is_array()) {
            for (const auto &v : item["value"]) {
              profile.jvm_args.push_back(v.get<std::string>());
            }
          }
        }
      }
    }
    if (args.contains("game") && args["game"].is_array()) {
      for (const auto &item : args["game"]) {
        if (item.is_string()) {
          profile.game_args.push_back(item.get<std::string>());
        } else if (item.is_object() && is_rule_allowed(item.value(
                                           "rules", nlohmann::json::array()))) {
          if (item["value"].is_string()) {
            profile.game_args.push_back(item["value"].get<std::string>());
          } else if (item["value"].is_array()) {
            for (const auto &v : item["value"]) {
              profile.game_args.push_back(v.get<std::string>());
            }
          }
        }
      }
    }
  } else if (version_json.contains("minecraftArguments")) {
    std::stringstream ss(version_json["minecraftArguments"].get<std::string>());
    std::string arg;
    while (ss >> arg) {
      profile.game_args.push_back(arg);
    }
    profile.jvm_args = {"-Djava.library.path=${natives_directory}", "-cp",
                        "${classpath}"};
  }

  return profile;
}

LaunchProfile ProfileResolver::resolve_forge(const nlohmann::json &forge_json,
                                             const LaunchProfile &vanilla_profile,
                                             const fs::path &meta_dir,
                                             std::vector<net::DownloadTask> &tasks) {
  LaunchProfile result = vanilla_profile;
  result.id = forge_json.value("id", result.id);

  if (forge_json.contains("mainClass")) {
    result.main_class = forge_json["mainClass"].get<std::string>();
  }

  auto get_lib_key = [](const std::string &coord) -> std::string {
    std::string clean = coord;
    auto at_pos = clean.find('@');
    if (at_pos != std::string::npos) {
      clean = clean.substr(0, at_pos);
    }
    std::vector<std::string> parts;
    std::stringstream ss(clean);
    std::string item;
    while (std::getline(ss, item, ':')) {
      parts.push_back(item);
    }
    if (parts.size() < 2) return clean;
    std::string key = parts[0] + ":" + parts[1];
    if (parts.size() >= 4 && !parts[3].empty()) {
      key += ":" + parts[3];
    }
    return key;
  };

  if (forge_json.contains("libraries") && forge_json["libraries"].is_array()) {
    for (const auto &lib : forge_json["libraries"]) {
      if (lib.contains("rules") && !is_rule_allowed(lib["rules"])) {
        continue;
      }

      if (lib.contains("clientreq") && lib["clientreq"].is_boolean() &&
          !lib["clientreq"].get<bool>()) {
        continue;
      }

      std::string name = lib.value("name", "");
      if (name.empty()) continue;

      std::string rel_path;
      std::string url;
      std::string sha1;

      if (lib.contains("downloads") && lib["downloads"].contains("artifact")) {
        const auto &art = lib["downloads"]["artifact"];
        rel_path = art.value("path", maven_to_path(name));
        url = art.value("url", "");
        sha1 = art.value("sha1", "");
      } else {
        rel_path = maven_to_path(name);
        std::string base_repo =
            lib.value("url", std::string("https://") + "libraries.minecraft.net" + "/");
        if (!base_repo.empty() && base_repo.back() != '/') {
          base_repo += '/';
        }
        if (base_repo.find("minecraftforge.net") != std::string::npos) {
          base_repo = std::string("https://") + "maven.minecraftforge.net" + "/";
        }
        url = base_repo + rel_path;
      }

      fs::path full_path = meta_dir / "libraries" / rel_path;
      if (!url.empty() && !fs::exists(full_path)) {
        tasks.push_back({url, full_path, sha1, full_path.filename().string()});
      }

      bool is_native = (rel_path.find("natives-") != std::string::npos) ||
                       (name.find(":natives-") != std::string::npos);

      Library new_lib{name, full_path.string(), url, sha1, is_native};
      std::string new_key = get_lib_key(name);

      bool replaced = false;
      for (auto &existing : result.libraries) {
        if (get_lib_key(existing.name) == new_key) {
          existing = new_lib;
          replaced = true;
          break;
        }
      }

      if (!replaced) {
        result.libraries.push_back(std::move(new_lib));
      }
    }
  }

  auto append_args = [&](const nlohmann::json &arr, std::vector<std::string> &target) {
    if (!arr.is_array()) return;
    for (const auto &item : arr) {
      if (item.is_string()) {
        target.push_back(item.get<std::string>());
      } else if (item.is_object() &&
                 is_rule_allowed(item.value("rules", nlohmann::json::array()))) {
        if (item["value"].is_string()) {
          target.push_back(item["value"].get<std::string>());
        } else if (item["value"].is_array()) {
          for (const auto &v : item["value"]) {
            target.push_back(v.get<std::string>());
          }
        }
      }
    }
  };

  if (forge_json.contains("arguments")) {
    const auto &args = forge_json["arguments"];
    if (args.contains("jvm")) {
      append_args(args["jvm"], result.jvm_args);
    }
    if (args.contains("game")) {
      append_args(args["game"], result.game_args);
    }
  } else if (forge_json.contains("minecraftArguments")) {
    result.game_args.clear();
    std::stringstream ss(forge_json["minecraftArguments"].get<std::string>());
    std::string arg;
    while (ss >> arg) {
      result.game_args.push_back(arg);
    }
  }

  return result;
}

} // namespace nexus::core
