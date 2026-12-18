import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import NexusUI
import "components"

ApplicationWindow {
    id: root
    width: 1000
    height: 650
    minimumWidth: 800
    minimumHeight: 500
    visible: true
    title: "Nexus Launcher"

    Image {
        anchors.fill: parent
        source: "qrc:/qt/qml/NexusUI/assets/images/background.png"
        fillMode: Image.PreserveAspectCrop
        clip: true
        asynchronous: true
    }

    Rectangle {
        anchors.centerIn: parent
        width: 340
        height: mainLayout.implicitHeight + 48
        color: "#A62B2B2B"

        ColumnLayout {
            id: mainLayout
            anchors.fill: parent
            anchors.margins: 24
            spacing: 8

            Rectangle {
                Layout.fillWidth: true
                Layout.bottomMargin: 4
                Layout.preferredHeight: 1
                color: "#66FFFFFF"
            }

            ShowList {
                id: profileSelector
                itemsModel: LauncherBridge.profiles
            }

            ShowList {
                id: versionSelector
                itemsModel: LauncherBridge.versions
            }

            ProgressBar {
                Layout.fillWidth: true
                visible: LauncherBridge.isBusy
                value: LauncherBridge.progress
            }

            Text {
                Layout.fillWidth: true
                visible: LauncherBridge.statusText !== ""
                text: LauncherBridge.statusText
                color: "#BDBDBD"
                font.pixelSize: 11
                elide: Text.ElideRight
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.topMargin: 4
                Layout.bottomMargin: 8
                Layout.preferredHeight: 1
                color: "#66FFFFFF"
            }

            LauncherButton {
                enabled: !LauncherBridge.isBusy && versionSelector.currentIndex >= 0
                text: {
                    var _versionsSync = LauncherBridge.versions;
                    if (LauncherBridge.isBusy) {
                        return "Downloading...";
                    }
                    return LauncherBridge.isVersionInstalled(versionSelector.currentIndex) ? "Enter the game" : "Install and play";
                }
                font.pixelSize: 16
                font.bold: true
                Layout.fillWidth: true
                Layout.preferredHeight: 48
                onClicked: LauncherBridge.play(profileSelector.currentIndex, versionSelector.currentIndex)
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 4
                LauncherButton {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 34
                    iconSource: "qrc:/qt/qml/NexusUI/assets/icons/chat.svg"
                    onClicked: console.log("Chat")
                }
                LauncherButton {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 34
                    iconSource: "qrc:/qt/qml/NexusUI/assets/icons/folder.svg"
                    onClicked: LauncherBridge.openInstanceFolder(versionSelector.currentIndex)
                }
                LauncherButton {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 34
                    iconSource: "qrc:/qt/qml/NexusUI/assets/icons/refresh.svg"
                    onClicked: LauncherBridge.refreshVersions()
                }
                LauncherButton {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 34
                    iconSource: "qrc:/qt/qml/NexusUI/assets/icons/menu.svg"
                    onClicked: console.log("Menu")
                }
            }
        }
    }
}
