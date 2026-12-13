import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import NexusUI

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
}
