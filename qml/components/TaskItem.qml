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

    height: Math.max(65, summary.height + 16)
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
        id: summary
        spacing: 3
        anchors.left: check.right
        anchors.leftMargin: 5
        anchors.right: remove.left
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter

        Text {
            width: parent.width
            text: root.title
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: root.completed ? Chloe.Theme.secondaryText : Chloe.Theme.foreground
            font.family: Chloe.Theme.medium
            font.pixelSize: 21
            font.strikeout: root.completed
        }

        Text {
            width: parent.width
            visible: root.due.length > 0
            text: root.due
            color: Chloe.Theme.secondaryText
            font.family: Chloe.Theme.medium
            font.pixelSize: 15
        }
    }

    ChloeButton {
        id: remove
        anchors.right: parent.right
        width: 56
        height: 54
        anchors.verticalCenter: parent.verticalCenter
        glyph: "trash"
        accessibleName: "Delete " + root.title
        onClicked: root.deletionRequested()
    }
}
