import QtQuick 2.15
import QtQuick.Controls 2.15
import ".." as Chloe

Rectangle {
    id: root
    property string title
    property string due
    property bool completed
    property int depth
    signal completionRequested(bool completed)
    signal deletionRequested()

    height: 66
    color: "transparent"

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: Chloe.Theme.pressed
    }

    CheckBox {
        id: check
        x: 2 + Math.min(root.depth, 3) * 16
        anchors.verticalCenter: parent.verticalCenter
        width: 46
        height: parent.height
        checked: root.completed
        nextCheckState: function() { return checkState }
        Accessible.name: root.completed ? "Reopen " + root.title : "Complete " + root.title
        onClicked: root.completionRequested(!root.completed)

        indicator: Rectangle {
            anchors.centerIn: parent
            width: 24
            height: 24
            radius: 3
            border.color: Chloe.Theme.foreground
            color: check.checked ? Chloe.Theme.foreground : "transparent"

            Text {
                anchors.centerIn: parent
                visible: check.checked
                text: "✓"
                font.pixelSize: 18
                color: Chloe.Theme.background
            }
        }
    }

    Column {
        anchors.left: check.right
        anchors.leftMargin: 5
        anchors.right: remove.left
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter

        Text {
            width: parent.width
            text: root.title
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: Chloe.Theme.foreground
            font.family: Chloe.Theme.thin
            font.weight: Font.Thin
            font.pixelSize: 30
            font.strikeout: root.completed
        }

        Text {
            width: parent.width
            visible: root.due.length > 0
            text: root.due
            color: Chloe.Theme.foreground
            font.family: Chloe.Theme.thin
            font.weight: Font.Thin
            font.pixelSize: 18
        }
    }

    ChloeButton {
        id: remove
        anchors.right: parent.right
        width: 72
        height: parent.height
        text: "Delete"
        fontPixelSize: 19
        onClicked: root.deletionRequested()
    }
}
