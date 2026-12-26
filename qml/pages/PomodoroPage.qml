import QtQuick 2.15
import Chloe.Services 1.0
import ".." as Chloe
import "../components"

Item {
    id: root
    objectName: "pomodoroPage"
    signal homeRequested()
    signal settingsRequested()

    readonly property int mode: pomodoroService.mode
    readonly property bool breakActive: mode === PomodoroService.Break ||
                                    mode === PomodoroService.ExtendedBreak

    PageHeader {
        id: header
        width: parent.width
        height: implicitHeight
        title: "Pomodoro"
        onBackRequested: root.homeRequested()
    }

    Column {
        anchors { top: header.bottom; left: parent.left; right: parent.right; topMargin: 8 }

        Text {
            objectName: "pomodoroCountdown"
            width: parent.width
            height: 174
            text: pomodoroService.countdown
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.family: Chloe.Theme.thin
            font.weight: Font.Thin
            font.pixelSize: Chloe.Theme.timerSize
            color: Chloe.Theme.foreground
        }

        Text {
            width: parent.width
            height: 44
            text: (root.breakActive ? (root.mode === PomodoroService.ExtendedBreak ? "Long break" : "Break")
                                : root.mode === PomodoroService.Ready ? "Ready"
                                : root.mode === PomodoroService.Paused ? "Paused" : "Focus")
                  + "  ·  " + pomodoroService.completedSessions + " completed"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.family: Chloe.Theme.medium
            font.pixelSize: 24
            color: Chloe.Theme.foreground
        }

        Text {
            width: parent.width
            height: root.height * 0.2
            text: clockService.time + " " + clockService.period
                  + (calendarService.currentTitle ? " - " + calendarService.currentTitle : "")
            textFormat: Text.PlainText
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.family: Chloe.Theme.medium
            font.pixelSize: 23
            color: Chloe.Theme.foreground
        }

        Row {
            width: parent.width - 40
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 10
            height: 56

            ChloeButton {
                objectName: "pomodoroPrimary"
                width: (parent.width - 20) / 3
                variant: "primary"
                height: parent.height
                text: root.breakActive ? "Stop" : root.mode === PomodoroService.Focus ? "Pause"
                                    : root.mode === PomodoroService.Paused ? "Resume" : "Start"
                onClicked: {
                    if (root.breakActive)
                        pomodoroService.stopBreak()
                    else if (root.mode === PomodoroService.Focus)
                        pomodoroService.pause()
                    else if (root.mode === PomodoroService.Paused)
                        pomodoroService.resume()
                    else
                        pomodoroService.start()
                }
            }
            ChloeButton {
                width: (parent.width - 20) / 3
                variant: "secondary"
                height: parent.height
                text: root.breakActive ? "Skip" : "Reset"
                onClicked: {
                    if (root.breakActive)
                        pomodoroService.skipBreak()
                    else
                        pomodoroService.reset()
                }
            }
            ChloeButton {
                width: (parent.width - 20) / 3
                variant: "secondary"
                height: parent.height
                text: root.breakActive ? "Extend" : root.mode === PomodoroService.Ready ? "Settings" : "Break"
                onClicked: {
                    if (root.breakActive)
                        pomodoroService.extendBreak()
                    else if (root.mode === PomodoroService.Ready)
                        root.settingsRequested()
                    else
                        pomodoroService.startBreak()
                }
            }
        }
    }
}
