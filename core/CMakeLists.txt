add_library(nexus-core STATIC
  src/http_client.cpp
  src/version_manifest.cpp
  src/downloader.cpp
)

target_include_directories(nexus-core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

target_link_libraries(nexus-core PUBLIC
  CURL::libcurl
  nlohmann_json::nlohmann_json
)

add_library(nexus::core ALIAS nexus-core)
