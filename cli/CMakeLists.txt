add_executable(nexus-cli main.cpp)

target_link_libraries(nexus-cli PRIVATE
  CLI11::CLI11
  nexus::core
)
