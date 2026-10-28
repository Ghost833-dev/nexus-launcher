add_executable(Launcher
    main.cpp
)

target_link_libraries(Launcher PRIVATE
    CLI11::CLI11
)
