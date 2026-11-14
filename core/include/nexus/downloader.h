#pragma once
#include <string>

namespace nexus {
std::string download_version_manifest(const std::string &id, const std::string &game_dir);
std::string download_client_jar(const std::string &id, const std::string &game_dir);

void download_libraries(const std::string &id, const std::string &game_dir);
void extract_natives(const std::string& id, const std::string& game_dir);
void launch_game(const std::string& id, const std::string& game_dir);
void download_assets(const std::string& id, const std::string& game_dir);
} // namespace nexus
