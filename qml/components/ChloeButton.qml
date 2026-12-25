import QtQuick 2.15
import ".." as Chloe

Rectangle {
    id: button
    property alias text: label.text
    property int fontPixelSize: 30
    signal clicked()

    activeFocusOnTab: true
    color: pointer.pressed || activeFocus ? Chloe.Theme.pressed : "transparent"
    Keys.onReturnPressed: clicked()
    Keys.onSpacePressed: clicked()

    Text {
        id: label
        anchors.centerIn: parent
        color: Chloe.Theme.foreground
        font.family: Chloe.Theme.thin
        font.weight: Font.Thin
        font.pixelSize: button.fontPixelSize
    }

    MouseArea {
        id: pointer
        anchors.fill: parent
        onClicked: button.clicked()
    }
}
