#include "CLI/CLI.hpp"
#include <iostream>

int main(int argc, char **argv) {
  CLI::App app{"Minecraft launcher"};
  app.require_subcommand(0, 1);

  // --version
  app.set_version_flag("--version", "0.1.0");
  
  // Subcommand show-list
  auto *show_list = app.add_subcommand("show-list", "Show version list");
  show_list->callback([](){
    std::cout << "List of versions\n";
  });

  // Subcommand download-version
  auto *download_list = app.add_subcommand("download-version", "Download the selected version");
  download_list->callback([](){
    std::cout << "Selected version downloaded\n";
  });

  CLI11_PARSE(app, argc, argv);

  if (app.get_subcommands().empty()) {
    std::cout << app.help() << "\n";
  }

  return 0;
}
