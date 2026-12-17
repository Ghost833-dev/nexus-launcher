file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS "src/*.cpp")

add_library(nexus-core STATIC ${CORE_SOURCES})

target_include_directories(nexus-core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

target_link_libraries(nexus-core PUBLIC
  CURL::libcurl
  nlohmann_json::nlohmann_json
  OpenSSL::Crypto
  PkgConfig::LIBZIP
)

add_library(nexus::core ALIAS nexus-core)
