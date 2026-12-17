import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ComboBox {
    id: showList
    Layout.fillWidth: true
    Layout.preferredHeight: 34
    property var itemsModel: []
    model: showList.itemsModel
    displayText: (model.length > 0 && currentIndex >= 0) ? model[currentIndex].name : "Loading..."

    background: Rectangle {
        color: showList.hovered ? "#525252" : "#424242"
        border.color: "#787878"
        border.width: 1
        radius: 2
    }

    contentItem: Text {
        leftPadding: 10
        rightPadding: showList.indicator.width + 10
        text: showList.displayText
        color: "#E0E0E0"
        font.pixelSize: 13
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: Text {
        x: showList.width - width - 10
        y: (showList.height - height) / 2
        text: "⌄"
        color: "#BDBDBD"
        font.pixelSize: 14
    }

    popup: Popup {
        y: showList.height + 2
        width: showList.width
        implicitHeight: Math.min(contentHeight, 240)
        padding: 1
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: showList.popup.visible ? showList.delegateModel : null
            currentIndex: showList.highlightedIndex
        }
        background: Rectangle {
            color: "#383838"
            border.color: "#787878"
            border.width: 1
        }
    }

    delegate: ItemDelegate {
        id: delegateItem
        width: ListView.view.width
        height: 30
        required property var modelData
        background: Rectangle {
            color: delegateItem.hovered ? "#595959" : "transparent"
        }
        contentItem: Text {
            text: delegateItem.modelData.name
            color: "#E0E0E0"
            font.pixelSize: 13
            verticalAlignment: Text.AlignVCenter
            leftPadding: 10
        }
    }
}
