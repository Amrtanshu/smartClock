import QtQuick 2.15
import "../components"

Item {
    id: root
    objectName: "menuPage"
    signal homeRequested()
    signal calendarRequested()
    signal pomodoroRequested()
    signal tasksRequested()

    Grid {
        id: options
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: homeButton.top
        anchors.margins: 40
        columns: 2

        ChloeButton {
            objectName: "calendarButton"
            width: options.width / 2
            height: options.height / 2
            fontPixelSize: 50
            text: "Calendar"
            onClicked: root.calendarRequested()
        }

        ChloeButton {
            objectName: "pomodoroButton"
            width: options.width / 2
            height: options.height / 2
            fontPixelSize: 50
            text: "Pomodoro"
            onClicked: root.pomodoroRequested()
        }

        ChloeButton {
            width: options.width / 2
            height: options.height / 2
            fontPixelSize: 50
            text: "Tasks"
            onClicked: root.tasksRequested()
        }

        ChloeButton {
            width: options.width / 2
            height: options.height / 2
            fontPixelSize: 50
            text: "Alarms"
            enabled: false
        }
    }

    ChloeButton {
        id: homeButton
        objectName: "homeButton"
        anchors.bottom: parent.bottom
        width: parent.width
        height: parent.height / 6
        fontPixelSize: 50
        text: "Home"
        onClicked: root.homeRequested()
    }
}
