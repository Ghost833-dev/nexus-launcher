#include "CLI/CLI.hpp"
#include "version_manifest.h"
#include <exception>
#include <iostream>

int main(int argc, char **argv) {
  CLI::App app{"Minecraft launcher"};
  app.require_subcommand(0, 1);
  app.set_version_flag("--version", "0.1.0");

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
        if(releases_only && v.type != "release") 
          continue;

        std::cout << v.type << "\t" << v.id << "\n";

        if (++shown >= limit) 
          break;
      }
    } catch (const std::exception &e) {
      std::cerr << "Error: " << e.what() << "\n";
    }
  });

  // Subcommand download-version
  auto *download_list = app.add_subcommand("download-version", "Download the selected version");
  download_list->callback([]() {
    std::cout << "Selected version downloaded\n";
  });

  CLI11_PARSE(app, argc, argv);

  if (app.get_subcommands().empty()) {
    std::cout << app.help() << "\n";
  }

  return 0;
}
