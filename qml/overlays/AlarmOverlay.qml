import QtQuick 2.15
import ".." as Chloe
import "../components"

FocusScope {
    id: root
    objectName: "alarmOverlay"
    visible: alarmService.ringing
    focus: visible
    onVisibleChanged: if (visible) forceActiveFocus()

    Rectangle {
        anchors.fill: parent
        color: Chloe.Theme.background
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onWheel: wheel.accepted = true
    }

    Text {
        anchors.top: parent.top
        anchors.topMargin: 55
        width: parent.width
        text: clockService.time + " " + clockService.period
        horizontalAlignment: Text.AlignHCenter
        color: Chloe.Theme.foreground
        font.family: Chloe.Theme.thin
        font.weight: Font.Thin
        font.pixelSize: 106
    }

    Text {
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: 18
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 28
        text: alarmService.ringingTitle
        textFormat: Text.PlainText
        elide: Text.ElideRight
        horizontalAlignment: Text.AlignHCenter
        color: Chloe.Theme.foreground
        font.family: Chloe.Theme.thin
        font.weight: Font.Thin
        font.pixelSize: 49
    }

    Text {
        anchors.bottom: actions.top
        width: parent.width
        text: alarmService.error
        horizontalAlignment: Text.AlignHCenter
        color: Chloe.Theme.error
        font.pixelSize: 21
    }

    Row {
        id: actions
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 32
        anchors.horizontalCenter: parent.horizontalCenter
        width: 700
        height: 90
        spacing: 20

        ChloeButton {
            objectName: "alarmSnooze"
            width: (parent.width - 20) / 2
            height: parent.height
            text: "Snooze · 5 min"
            variant: "primary"
            fontPixelSize: 29
            onClicked: alarmService.snooze()
        }

        ChloeButton {
            objectName: "alarmDismiss"
            width: (parent.width - 20) / 2
            height: parent.height
            text: "Dismiss"
            variant: "secondary"
            fontPixelSize: 29
            onClicked: alarmService.dismiss()
        }
    }
}
