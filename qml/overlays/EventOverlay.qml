import QtQuick 2.15
import QtQuick.Controls 2.15
import ".." as Chloe
import "../components"

FocusScope {
    id: root
    visible: eventNotifications.visible
    focus: visible
    onVisibleChanged: if (visible) forceActiveFocus()

    Rectangle { anchors.fill: parent; color: Chloe.Theme.background }
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onWheel: wheel.accepted = true
    }
    Text {
        id: heading
        anchors { top: parent.top; horizontalCenter: parent.horizontalCenter; topMargin: 41 }
        text: eventNotifications.events.length > 1 ? "Events starting" : "Event starting"
        color: Chloe.Theme.accent
        font.pixelSize: Chloe.Theme.headingSize
        font.family: Chloe.Theme.medium
    }

    ListView {
        id: notices
        anchors { top: heading.bottom; bottom: dismiss.top; left: parent.left; right: parent.right; margins: 21 }
        clip: true
        model: eventNotifications.events
        delegate: Column {
            width: notices.width - 12
            spacing: 6
            Text {
                width: parent.width
                text: modelData.title
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                color: Chloe.Theme.foreground
                font.family: Chloe.Theme.medium
                font.pixelSize: 32
            }
            Text {
                width: parent.width
                text: modelData.time + (modelData.calendar ? "  ·  " + modelData.calendar : "")
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                color: Chloe.Theme.secondaryText
                font.pixelSize: 19
            }
            Item { height: 12 }
        }
        ScrollBar.vertical: ScrollBar {}
    }

    ChloeButton {
        id: dismiss
        anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter; bottomMargin: 39 }
        width: 196; height: 62
        variant: "primary"
        text: "Dismiss"
        onClicked: eventNotifications.dismiss()
    }
}
