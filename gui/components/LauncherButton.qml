import QtQuick
import QtQuick.Controls
import QtQuick.Effects

Button {
    id: control
    property url iconSource: ""
    property int iconSize: 20
    property color iconColor: control.hovered ? "#FFFFFF" : "#D0D0D0"

    background: Rectangle {
        implicitWidth: 60
        implicitHeight: 36
        radius: 2
        color: control.pressed ? "#474747" : (control.hovered ? "#666666" : "#595959")
        border.color: control.hovered ? "#999999" : "#787878"
        border.width: 1
        Behavior on color {
            ColorAnimation {
                duration: 100
            }
        }
    }

    contentItem: Item {
        Text {
            anchors.centerIn: parent
            text: control.text
            visible: control.text !== ""
            font: control.font
            color: control.enabled ? "#E0E0E0" : "#888888"
        }

        Image {
            id: iconImg
            anchors.centerIn: parent
            source: control.iconSource
            sourceSize: Qt.size(control.iconSize, control.iconSize)
            visible: false
        }

        MultiEffect {
            anchors.fill: iconImg
            source: iconImg
            visible: control.iconSource !== ""
            brightness: 1.0
            colorization: 1.0
            colorizationColor: control.iconColor
        }
    }
}
