find_package(Qt6 REQUIRED COMPONENTS Quick)

qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(nexus-gui
  main.cpp
)

qt_add_qml_module(nexus-gui
  URI NexusUI
  VERSION 1.0
  QML_FILES
    qml/Main.qml
    qml/components/ShowList.qml
    qml/components/LauncherButton.qml
    # qml/theme/Theme.qml
    # qml/components/NavButton.qml
    # qml/components/InstanceCard.qml
    # qml/pages/InstancesPage.qml
    # qml/pages/ModpacksPage.qml
    # qml/pages/SettingsPage.qml
    RESOURCES
      assets/images/background.png
)

set(QT_QML_GENERATE_QMLLS_INI ON)
set_source_files_properties(qml/theme/Theme.qml PROPERTIES
  QT_QML_SINGLETON_TYPE TRUE
)

target_link_libraries(nexus-gui PRIVATE
  Qt6::Quick
  nexus-core
)
