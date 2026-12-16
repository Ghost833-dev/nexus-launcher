import QtQuick
import QtQuick.Controls

Button {
    id: control
    property url iconSource: ""
    property int iconSize: 20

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
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }

        Image {
            anchors.centerIn: parent
            source: control.iconSource
            visible: control.iconSource !== ""
            width: control.iconSize
            height: control.iconSize
            fillMode: Image.PreserveAspectFit
            smooth: true
        }
    }
}
