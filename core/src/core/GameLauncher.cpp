#include "nexus/core/GameLauncher.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unordered_map>
#include <zip.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/types.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace {

std::string replace_all(std::string str, const std::string &from, const std::string &to) {
  if (from.empty())
    return str;
  size_t start_pos = 0;
  while ((start_pos = str.find(from, start_pos)) != std::string::npos) {
    str.replace(start_pos, from.length(), to);
    start_pos += to.length();
  }
  return str;
}

std::string
substitute_vars(const std::string &arg,
                const std::unordered_map<std::string, std::string> &vars) {
  std::string result = arg;
  for (const auto &[key, val] : vars) {
    result = replace_all(result, "${" + key + "}", val);
  }
  return result;
}

char classpath_separator() {
#if defined(_WIN32)
  return ';';
#else
  return ':';
#endif
}

} // namespace

namespace nexus::core {

void GameLauncher::extract_natives(const LaunchProfile &profile,
                                   const fs::path &natives_dir) {
  fs::path root_nat_dir = fs::weakly_canonical(natives_dir);
  fs::path java_nat_dir = root_nat_dir / "java";
  fs::create_directories(root_nat_dir);
  fs::create_directories(java_nat_dir);
  fs::create_directories(root_nat_dir / "jna");
  fs::create_directories(root_nat_dir / "lwjgl");
  fs::create_directories(root_nat_dir / "netty");

  for (const auto &lib : profile.libraries) {
    bool is_nat = lib.is_native || (lib.path.find("natives-") != std::string::npos);
    if (!is_nat || !fs::exists(lib.path)) {
      continue;
    }

    int err = 0;
    zip_t *archive = zip_open(lib.path.c_str(), ZIP_RDONLY, &err);
    if (!archive)
      continue;

    zip_int64_t num_entries = zip_get_num_entries(archive, 0);
    for (zip_int64_t i = 0; i < num_entries; ++i) {
      const char *name_cstr = zip_get_name(archive, i, 0);
      if (!name_cstr)
        continue;

      std::string entry_name(name_cstr);
      if (entry_name.back() == '/' || entry_name.starts_with("META-INF/")) {
        continue;
      }

      fs::path entry_path(entry_name);
      std::string ext = entry_path.extension().string();
      if (ext != ".dll" && ext != ".so" && ext != ".dylib") {
        continue;
      }

#if defined(__x86_64__) || defined(_M_X64)
      if (entry_name.find("arm64") != std::string::npos ||
          entry_name.find("x86/") != std::string::npos) {
        continue;
      }
#elif defined(__aarch64__) || defined(_M_ARM64)
      if (entry_name.find("x64") != std::string::npos ||
          entry_name.find("x86/") != std::string::npos) {
        continue;
      }
#endif

      fs::path out_root = root_nat_dir / entry_path.filename();
      fs::path out_java = java_nat_dir / entry_path.filename();

      zip_file_t *zf = zip_fopen_index(archive, i, 0);
      if (!zf)
        continue;

      std::ofstream out1(out_root, std::ios::binary);
      std::ofstream out2(out_java, std::ios::binary);
      char buf[8192];
      zip_int64_t bytes_read = 0;
      while ((bytes_read = zip_fread(zf, buf, sizeof(buf))) > 0) {
        out1.write(buf, bytes_read);
        out2.write(buf, bytes_read);
      }
      zip_fclose(zf);
    }
    zip_close(archive);
  }
}

std::vector<std::string> GameLauncher::build_command(
    const LaunchProfile &profile, const PlayerProfile &player,
    const LaunchSettings &settings, const fs::path &meta_dir,
    const fs::path &natives_dir) {
  std::string cp;
  const char sep = classpath_separator();

  for (const auto &lib : profile.libraries) {
    if (fs::exists(lib.path)) {
      if (!cp.empty())
        cp += sep;
      cp += fs::weakly_canonical(lib.path).string();
    }
  }

  bool is_modern_forge =
      (profile.main_class.find("bootstrap") != std::string::npos) ||
      (profile.main_class.find("modlauncher") != std::string::npos);

  if (!is_modern_forge && !profile.client_jar_path.empty() &&
      fs::exists(profile.client_jar_path)) {
    if (!cp.empty())
      cp += sep;
    cp += fs::weakly_canonical(profile.client_jar_path).string();
  }

  fs::path game_dir = settings.game_dir.empty()
                          ? (meta_dir.parent_path() / "instances" / profile.id)
                          : fs::path(settings.game_dir);
  fs::create_directories(game_dir);

  std::unordered_map<std::string, std::string> vars = {
      {"auth_player_name", player.username.empty() ? "Player" : player.username},
      {"version_name", profile.id},
      {"game_directory", fs::weakly_canonical(game_dir).string()},
      {"assets_root", fs::weakly_canonical(meta_dir / "assets").string()},
      {"assets_index_name", profile.asset_index_id},
      {"auth_uuid", player.uuid.empty() ? "00000000-0000-0000-0000-000000000000" : player.uuid},
      {"auth_access_token", player.access_token.empty() ? "0" : player.access_token},
      {"user_type", "mojang"},
      {"version_type", "NexusLauncher"},
      {"natives_directory", fs::weakly_canonical(natives_dir).string()},
      {"launcher_name", "NexusLauncher"},
      {"launcher_version", "1.0"},
      {"classpath", cp},
      {"clientid", "0"},
      {"auth_xuid", "0"},
      {"user_properties", "{}"},
      {"auth_session", player.access_token.empty() ? "offline" : player.access_token},
      {"game_assets", fs::weakly_canonical(meta_dir / "assets" / "virtual" / "legacy").string()},
      {"library_directory", fs::weakly_canonical(meta_dir / "libraries").string()},
      {"classpath_separator", std::string(1, sep)}};

  auto normalize_arg = [](std::string val) {
#if defined(_WIN32)
    if (val.find(":\\") != std::string::npos) {
      std::replace(val.begin(), val.end(), '/', '\\');
    }
#endif
    return val;
  };

  std::vector<std::string> cmd;
  cmd.push_back(settings.java_path.empty() ? "java" : settings.java_path);
  cmd.push_back("-Xmx" + std::to_string(settings.max_ram_mb) + "M");

  for (const auto &arg : profile.jvm_args) {
    cmd.push_back(normalize_arg(substitute_vars(arg, vars)));
  }

  cmd.push_back(profile.main_class);

  for (const auto &arg : profile.game_args) {
    cmd.push_back(normalize_arg(substitute_vars(arg, vars)));
  }

  return cmd;
}

void GameLauncher::launch(const LaunchProfile &profile,
                          const PlayerProfile &player,
                          const LaunchSettings &settings,
                          const fs::path &meta_dir) {
  fs::path natives_dir = meta_dir / "versions" / profile.id / "natives";
  extract_natives(profile, natives_dir);

  std::vector<std::string> cmd =
      build_command(profile, player, settings, meta_dir, natives_dir);

  fs::path game_dir = settings.game_dir.empty()
                          ? (meta_dir.parent_path() / "instances" / profile.id)
                          : fs::path(settings.game_dir);

#if defined(_WIN32)
  std::string java_bin = cmd[0];
  if (java_bin == "java" || java_bin == "javaw" || java_bin == "javaw.exe") {
    bool found = false;
    if (const char *jh = std::getenv("JAVA_HOME")) {
      fs::path p = fs::path(jh) / "bin" / "javaw.exe";
      if (fs::exists(p)) {
        java_bin = p.string();
        found = true;
      }
    }
    if (!found) {
      const std::vector<fs::path> roots = {
          "C:/Program Files/Java", "C:/Program Files/Eclipse Adoptium",
          "C:/Program Files/Microsoft", "C:/Program Files/Zulu"};
      for (const auto &root : roots) {
        std::error_code ec;
        if (!fs::exists(root, ec) || !fs::is_directory(root, ec))
          continue;
        std::vector<fs::path> dirs;
        for (const auto &entry : fs::directory_iterator(root, ec)) {
          if (fs::exists(entry.path() / "bin" / "javaw.exe", ec)) {
            dirs.push_back(entry.path() / "bin" / "javaw.exe");
          }
        }
        if (!dirs.empty()) {
          std::sort(dirs.begin(), dirs.end());
          java_bin = dirs.back().string();
          found = true;
          break;
        }
      }
    }
    if (!found) {
      java_bin = "javaw.exe";
    }
  }

  bool supports_argfile = (java_bin.find("java-8") == std::string::npos) &&
                          (java_bin.find("1.8") == std::string::npos) &&
                          (java_bin.find("jre8") == std::string::npos) &&
                          (java_bin.find("jdk8") == std::string::npos);

  std::string cmd_line;
  if (supports_argfile) {
    fs::path argfile_path = game_dir / "nexus_jvm_args.txt";
    {
      std::ofstream arg_out(argfile_path, std::ios::binary);
      for (size_t i = 1; i < cmd.size(); ++i) {
        std::string escaped = replace_all(cmd[i], "\\", "\\\\");
        escaped = replace_all(escaped, "\"", "\\\"");
        arg_out << "\"" << escaped << "\"\n";
      }
    }
    cmd_line = "\"" + java_bin + "\" \"@" + argfile_path.string() + "\"";
  } else {
    cmd_line = "\"" + java_bin + "\"";
    for (size_t i = 1; i < cmd.size(); ++i) {
      std::string arg = cmd[i];
      arg = replace_all(arg, "\"", "\\\"");
      cmd_line += " \"" + arg + "\"";
    }
  }

  fs::path log_path = game_dir / "minecraft_launch.log";
  SECURITY_ATTRIBUTES sa{};
  sa.nLength = sizeof(sa);
  sa.bInheritHandle = TRUE;

  HANDLE hLog = CreateFileA(log_path.string().c_str(), GENERIC_WRITE,
                            FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

  STARTUPINFOA si{};
  si.cb = sizeof(si);
  if (hLog != INVALID_HANDLE_VALUE) {
    si.dwFlags |= STARTF_USESTDHANDLES;
    si.hStdOutput = hLog;
    si.hStdError = hLog;
  }

  PROCESS_INFORMATION pi{};
  BOOL ok = CreateProcessA(nullptr, cmd_line.data(), nullptr, nullptr, TRUE,
                           CREATE_NO_WINDOW, nullptr, game_dir.string().c_str(),
                           &si, &pi);

  if (hLog != INVALID_HANDLE_VALUE) {
    CloseHandle(hLog);
  }
  if (!ok) {
    DWORD err = GetLastError();
    throw std::runtime_error("Win32 err " + std::to_string(err) +
                             " | bin: " + java_bin);
  }
  CloseHandle(pi.hProcess);
  CloseHandle(pi.hThread);
#else
  pid_t pid = fork();
  if (pid < 0) {
    throw std::runtime_error("fork() failed while launching Minecraft");
  }
  if (pid == 0) {
    fs::current_path(game_dir);
    std::vector<char *> argv;
    argv.reserve(cmd.size() + 1);
    for (auto &s : cmd) {
      argv.push_back(s.data());
    }
    argv.push_back(nullptr);
    execvp(argv[0], argv.data());
    perror("execvp failed");
    _exit(127);
  }
#endif
}
} // namespace nexus::core
