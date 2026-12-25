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

    Column {
        anchors.fill: parent

        Text {
            objectName: "pomodoroCountdown"
            width: parent.width
            height: root.height * 0.4
            text: pomodoroService.countdown
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.family: Chloe.Theme.thin
            font.weight: Font.Thin
            font.pixelSize: 180
            color: Chloe.Theme.foreground
        }

        Text {
            width: parent.width
            height: root.height * 0.2
            text: (root.breakActive ? (root.mode === PomodoroService.ExtendedBreak ? "Extended Break" : "Break")
                                : root.mode === PomodoroService.Ready ? "Ready"
                                : root.mode === PomodoroService.Paused ? "Paused" : "Pomo")
                  + " || Count - " + pomodoroService.completedSessions
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.family: Chloe.Theme.thin
            font.weight: Font.Thin
            font.pixelSize: 60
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
            font.family: Chloe.Theme.thin
            font.weight: Font.Thin
            font.pixelSize: 40
            color: Chloe.Theme.foreground
        }

        Row {
            width: parent.width
            height: root.height * 0.2

            ChloeButton {
                width: parent.width / 4
                height: parent.height
                text: "Home"
                onClicked: root.homeRequested()
            }
            ChloeButton {
                objectName: "pomodoroPrimary"
                width: parent.width / 4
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
                width: parent.width / 4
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
                width: parent.width / 4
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
