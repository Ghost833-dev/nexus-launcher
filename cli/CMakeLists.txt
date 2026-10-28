find_package(CURL REQUIRED)

add_executable(Launcher
    main.cpp
)

target_link_libraries(Launcher PRIVATE
    CLI11::CLI11
    nlohmann_json::nlohmann_json
    CURL::libcurl
)
