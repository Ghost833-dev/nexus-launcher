import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ComboBox {
    id: showList
    Layout.fillWidth: true
    property var itemsModel: []
    model: showList.itemsModel
    displayText: model.length > 0 ? model[currentIndex].name : ""
    delegate: ItemDelegate {
        id: delegateItem
        width: ListView.view.width
        height: 30
        required property var modelData
        Text {
            text: delegateItem.modelData.name
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.leftMargin: 12
            color: "black"
        }
    }
}
