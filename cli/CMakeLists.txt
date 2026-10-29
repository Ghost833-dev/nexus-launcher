find_package(CURL REQUIRED)

add_executable(NexusLauncher
    main.cpp
    http_client.cpp
    version_manifest.cpp
)

target_link_libraries(NexusLauncher PRIVATE
    CLI11::CLI11
    nlohmann_json::nlohmann_json
    CURL::libcurl
)
