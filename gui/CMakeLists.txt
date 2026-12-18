find_package(Qt6 REQUIRED COMPONENTS Gui Quick QuickControls2 Svg)

qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(nexus-gui WIN32
  main.cpp
)

qt_add_qml_module(nexus-gui
  URI NexusUI
  VERSION 1.0
  SOURCES
    LauncherBridge.h
    LauncherBridge.cpp
  QML_FILES
    Main.qml
    components/ShowList.qml
    components/LauncherButton.qml
  RESOURCES
    assets/images/background.png
    assets/icons/chat.svg
    assets/icons/folder.svg
    assets/icons/refresh.svg
    assets/icons/menu.svg
)

set(QT_QML_GENERATE_QMLLS_INI ON)

target_link_libraries(nexus-gui PRIVATE
  Qt6::Gui
  Qt6::Quick
  Qt6::QuickControls2
  Qt6::Svg
  nexus-core
)
