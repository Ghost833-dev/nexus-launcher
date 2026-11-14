#include "CLI/CLI.hpp"
#include "nexus/downloader.h"
#include <nexus/version_manifest.h>
#include <exception>
#include <iostream>
#include <string>

int main(int argc, char **argv) {
  CLI::App app{"Nexus Minecraft Launcher"};
  app.require_subcommand(0, 1);
  app.set_version_flag("--version", NEXUS_VERSION);

  // Subcommand show-list
  auto *show_list = app.add_subcommand("show-list", "Show version list");

  int limit = 20;
  show_list->add_option("--limit,-n", limit, "How many versions to show");

  bool releases_only = false;
  show_list->add_flag("--release-only", releases_only, "Only releases");

  show_list->callback([&]() {
    try {
      auto manifest = fetch_version_manifest();
      std::cout << "Latest release:  " << manifest.latest_release << "\n";
      std::cout << "Latest snapshot: " << manifest.latest_snapshot << "\n";

      int shown = 0;
      for (const auto &v : manifest.versions) {
        if(releases_only && v.type != "release") continue;
        std::cout << v.type << "\t" << v.id << "\n";
        if (++shown >= limit) break;
      }
    } catch (const std::exception &e) {
      std::cerr << "Error: " << e.what() << "\n";
    }
  });

  // Subcommand download-version
  auto *download = app.add_subcommand("download-version", "Download the selected version");

  std::string id{};
  download->add_option("--id", id, "Version ID (e.g. 1.21.4)")->required();

  std::string dir{"."};
  download->add_option("--dir", dir, "Download path")->capture_default_str();

  download->callback([&]() {
    try {
      std::string saved = nexus::download_version_manifest(id, dir);
      std::cout << "Saved: " << saved << "\n";
    } catch (const std::exception &e) {
      std::cerr << "Error: " << e.what() << "\n";
    }
  });

  // Subcommand download-client
  auto *download_client = app.add_subcommand("download-client", "Download the client jar");

  std::string client_id{};
  download_client->add_option("--id", client_id, "Version ID (e.g. 1.21.4)")->required();

  std::string client_dir{"."};
  download_client->add_option("--dir", client_dir, "Game directory")->capture_default_str();

  download_client->callback([&]() {
    try {
      std::string saved = nexus::download_client_jar(client_id, client_dir);
      std::cout << "Saved: " << saved << "\n";
    } catch (const std::exception &e) {
      std::cerr << "Error: " << e.what() << "\n";
    }
  });

  // Subcommand download-libraries
  auto *download_libs = app.add_subcommand("download-libs", "Download libraries for a version");

  std::string libs_id{};
  download_libs->add_option("--id", libs_id, "Version ID")->required();

  std::string libs_dir{"."};
  download_libs->add_option("--dir", libs_dir, "Game directory")->capture_default_str();

  download_libs->callback([&]() {
    try {
      nexus::download_libraries(libs_id, libs_dir);
    } catch (const std::exception &e) {
      std::cerr << "Error: " << e.what() << "\n";
    }
  });

  // Subcommand extract-natives
  auto *extract_natives = app.add_subcommand("extract-natives", "Extract native libraries");

  std::string ext_id{};
  extract_natives->add_option("--id", ext_id, "Version ID")->required();

  std::string ext_dir{"."};
  extract_natives->add_option("--dir", ext_dir, "Game directory")->capture_default_str();

  extract_natives->callback([&]() {
    try {
      nexus::extract_natives(ext_id, ext_dir);
    } catch (const std::exception& e) {
      std::cerr << "Error: " << e.what() << "\n";
    }
  });

  // Subcommand download-assets
  auto *download_assets_cmd = app.add_subcommand("download-assets", "Download game assets (textures, sounds)");

  std::string assets_id{};
  download_assets_cmd->add_option("--id", assets_id, "Version ID")->required();

  std::string assets_dir{"."};
  download_assets_cmd->add_option("--dir", assets_dir, "Game directory")->capture_default_str();

  download_assets_cmd->callback([&]() {
    try {
      nexus::download_assets(assets_id, assets_dir);
    } catch (const std::exception& e) {
      std::cerr << "Error: " << e.what() << "\n";
    }
  });

  // Subcommand launch
  auto *launch = app.add_subcommand("launch", "Launch the game");

  std::string launch_id{};
  launch->add_option("--id", launch_id, "Version ID")->required();

  std::string launch_dir{"."};
  launch->add_option("--dir", launch_dir, "Game directory")->capture_default_str();

  launch->callback([&]() {
    try {
      nexus::launch_game(launch_id, launch_dir);
    } catch (const std::exception& e) {
      std::cerr << "Error: " << e.what() << "\n";
    }
  });

  CLI11_PARSE(app, argc, argv);
  if (argc == 1) {
    std::cout << app.help() << "\n";
  }

  return 0;
}
