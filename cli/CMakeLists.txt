add_executable(nexus-cli main.cpp)

target_compile_definitions(nexus-cli PRIVATE NEXUS_VERSION="${PROJECT_VERSION}")

target_link_libraries(nexus-cli PRIVATE
  CLI11::CLI11
  nexus::core
)
