#include <filesystem>
#include <fstream>
#include <ios>
#include <iostream>
#include <nexus/downloader.h>
#include <nexus/http_client.h>
#include <nexus/version_manifest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <thread>

namespace fs = std::filesystem;

namespace nexus {

std::string download_version_manifest(const std::string &id, const std::string &game_dir) {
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
    if (!j.contains("id") || j["id"] != id) {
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

std::string download_client_jar(const std::string &id, const std::string &game_dir) {
  fs::path version_dir = fs::path(game_dir) / "versions" / id;
  fs::path json_path = version_dir / (id + ".json");

  if (!fs::exists(json_path)) {
    throw std::runtime_error("Manifest not found. Run download-version first");
  }

  std::ifstream ifs(json_path);
  if (!ifs) {
    throw std::runtime_error("Cannot open manifest: " + json_path.string());
  }

  nlohmann::json j;
  ifs >> j;

  if (!j.contains("downloads") || !j["downloads"].contains("client")) {
    throw std::runtime_error("No client download info in manifest");
  }
  std::string url = j["downloads"]["client"]["url"];
  std::string expected_sha1 = j["downloads"]["client"]["sha1"];

  std::string raw = http::get(url);

  // TODO SHA1 Check

  fs::path out_file = version_dir / (id + ".jar");
  std::ofstream ofs(out_file, std::ios::binary);
  if (!ofs) {
    throw std::runtime_error("Cannot write to " + out_file.string());
  }
  ofs.write(raw.data(), static_cast<std::streamsize>(raw.size()));

  return out_file.string();
}

bool is_library_allowed(const nlohmann::json &lib) {
  if (!lib.contains("rules")) return true;

  bool allowed = false;
  for (const auto &rule : lib["rules"]) {
    std::string action = rule["action"];
    if (action == "allow") {
      if (!rule.contains("os")) {
        allowed = true;
      } else {
        std::string os_name = rule["os"]["name"];
        #ifdef _WIN32
          if (os_name == "windows") allowed = true;
        #elif __APPLE__
          if (os_name == "osx") allowed = true;
        #elif __linux__
          if (os_name == "linux") allowed = true;
        #endif
      }
    } else if (action == "disallow") {
      if (rule.contains("os")) {
        std::string os_name = rule["os"]["name"];
        #ifdef _WIN32
          if (os_name == "windows") allowed = false;
        #elif __APPLE__
          if (os_name == "osx") allowed = false;
        #elif __linux__
          if (os_name == "linux") allowed = false;
        #endif
      }
    }
  }
  return allowed;
}

void download_libraries(const std::string &id, const std::string &game_dir) {
  fs::path version_dir = fs::path(game_dir) / "versions" / id;
  fs::path json_path = version_dir / (id + ".json");
  fs::path libs_dir = fs::path(game_dir) / "libraries";

  if (!fs::exists(json_path)) {
    throw std::runtime_error("Manifest not found. Run download-version first");
  }

  std::ifstream ifs(json_path);
  nlohmann::json j;
  ifs >> j;

  if (!j.contains("libraries")) {
    throw std::runtime_error("No libraries in manifest");
  }

  int downloaded = 0;
  for (const auto &lib : j["libraries"]) {
    if (!is_library_allowed(lib)) continue;
    if (!lib.contains("downloads") || !lib["downloads"].contains("artifact")) continue;

    auto artifact = lib["downloads"]["artifact"];
    std::string path = artifact["path"];
    std::string url = artifact["url"];

    fs::path out_file = libs_dir / path;
    fs::create_directories(out_file.parent_path());

    if (fs::exists(out_file)) continue;

    std::cout << "Downloading: " << path << "\n";
    std::string raw = http::get(url);
    std::ofstream ofs(out_file, std::ios::binary);
    ofs.write(raw.data(), static_cast<std::streamsize>(raw.size()));
    downloaded++;
  }
  std::cout << "Libraries downloaded: " << downloaded << "\n";
}

void extract_natives(const std::string& id, const std::string& game_dir) {
  fs::path version_dir = fs::path(game_dir) / "versions" / id;
  fs::path json_path = version_dir / (id + ".json");
  fs::path natives_dir = version_dir / "natives";

  if (!fs::exists(json_path)) {
    throw std::runtime_error("Manifest not found. Run download-version first");
  }

  std::ifstream ifs(json_path);
  nlohmann::json j;
  ifs >> j;

  fs::create_directories(natives_dir);

  int extracted = 0;
  for (const auto& lib : j["libraries"]) {
    if (!lib.contains("downloads") || !lib["downloads"].contains("artifact")) continue;

    std::string path = lib["downloads"]["artifact"]["path"];
    if (path.find("natives") != std::string::npos) {
      fs::path jar_file = fs::path(game_dir) / "libraries" / path;

      if (!fs::exists(jar_file)) {
        std::cerr << "Warning: Native jar not found: " << jar_file << "\n";
        continue;
      }

      std::string cmd = "unzip -o -q \"" + jar_file.string() + "\" -d \"" + natives_dir.string() + "\"";

      int res = std::system(cmd.c_str());
      if (res != 0) {
        std::cerr << "Warning: Failed to extract " << jar_file << "\n";
      } else {
        extracted++;
      }
    }
  }
  std::cout << "Extracted " << extracted << " native archives to " << natives_dir << "\n";
}

void launch_game(const std::string& id, const std::string& game_dir) {
  fs::path game_path = fs::absolute(game_dir);
  fs::path version_dir = game_path / "versions" / id;
  fs::path libs_dir = game_path / "libraries";
  fs::path natives_dir = version_dir / "natives";
  fs::path jar_file = version_dir / (id + ".jar");

  std::ifstream ifs(version_dir / (id + ".json"));
  nlohmann::json j;
  ifs >> j;

  std::string main_class = j["mainClass"];

  std::string classpath = jar_file.string();
  for (const auto& lib : j["libraries"]) {
    if (!lib.contains("downloads") || !lib["downloads"].contains("artifact")) continue;
    std::string path = lib["downloads"]["artifact"]["path"];
    if (path.find("natives") == std::string::npos) {
      classpath += ":" + (libs_dir / path).string();
    }
  }

  std::vector<std::string> args;
  args.push_back("java");
  args.push_back("-Xmx2048M");
  args.push_back("-Djava.library.path=" + natives_dir.string());
  args.push_back("-cp");
  args.push_back(classpath);
  args.push_back(main_class);
  args.push_back("--username");
  args.push_back("Player");
  args.push_back("--version");
  args.push_back(id);
  args.push_back("--gameDir");
  args.push_back(game_path.string());
  args.push_back("--assetsDir");
  args.push_back((game_path / "assets").string());
  args.push_back("--assetIndex");
  args.push_back(j["assetIndex"]["id"].get<std::string>());
  args.push_back("--uuid");
  args.push_back("00000000000000000000000000000000");
  args.push_back("--accessToken");
  args.push_back("offline");

  std::vector<char*> c_args;
  for (auto& s : args) c_args.push_back(s.data());
  c_args.push_back(nullptr);

  std::cout << "Launching Minecraft...\n";

  execvp("java", c_args.data());

  throw std::runtime_error("Failed to execute java. Is Java installed?");
}

void download_assets(const std::string& id, const std::string& game_dir) {
  fs::path version_dir = fs::path(game_dir) / "versions" / id;
  fs::path assets_dir = fs::path(game_dir) / "assets";
  fs::path indexes_dir = assets_dir / "indexes";
  fs::path objects_dir = assets_dir / "objects";
  fs::path json_path = version_dir / (id + ".json");

  std::ifstream ifs(json_path);
  nlohmann::json j;
  ifs >> j;

  std::string asset_index_id = j["assetIndex"]["id"];
  std::string asset_index_url = j["assetIndex"]["url"];
  fs::path index_file = indexes_dir / (asset_index_id + ".json");

  if (!fs::exists(index_file)) {
    fs::create_directories(indexes_dir);
    std::cout << "Downloading asset index: " << asset_index_id << "\n";
    http::download_file(asset_index_url, index_file.string());
  }

  std::ifstream index_ifs(index_file);
  nlohmann::json index_json;
  index_ifs >> index_json;

  struct AssetTask { std::string hash; std::string url; fs::path path; };
  std::vector<AssetTask> tasks;

  for (auto& [name, obj] : index_json["objects"].items()) {
    std::string hash = obj["hash"];
    std::string prefix = hash.substr(0, 2);
    fs::path obj_path = objects_dir / prefix / hash;
    
    if (!fs::exists(obj_path)) {
      tasks.push_back({
        hash,
        "https://resources.download.minecraft.net/" + prefix + "/" + hash,
        obj_path
      });
    }
  }

  std::cout << "Assets to download: " << tasks.size() << "\n";
  std::atomic<size_t> current{0};
  auto worker = [&]() {
    while (true) {
      size_t i = current.fetch_add(1);
      if (i >= tasks.size()) break;

      auto& task = tasks[i];
      try {
        fs::create_directories(task.path.parent_path());
        http::download_file(task.url, task.path.string());
      } catch (const std::exception& e) {
        std::cerr << "Failed to download " << task.hash << ": " << e.what() << "\n";
      }
    }
  };

  std::vector<std::thread> threads;
  for (int i = 0; i < 8; ++i) threads.emplace_back(worker);
  for (auto& t : threads) t.join();

  std::cout << "Assets download complete.\n";
}

} // namespace nexus
