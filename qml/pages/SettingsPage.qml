import QtQuick 2.15
import QtQuick.Controls 2.15
import ".." as Chloe
import "../components"

Item {
    id: root
    objectName: "pomodoroSettingsPage"
    signal finished()
    property bool saveFailed: false

    component DurationRow: Row {
        id: row
        property string label
        property alias value: slider.value
        property alias minimum: slider.from
        property alias maximum: slider.to

        Text {
            width: row.width * 0.32
            height: row.height
            text: row.label
            verticalAlignment: Text.AlignVCenter
            font.family: Chloe.Theme.thin
            font.weight: Font.Thin
            font.pixelSize: 40
            color: Chloe.Theme.foreground
        }

        Slider {
            id: slider
            width: row.width * 0.54
            height: row.height
            stepSize: 1
            snapMode: Slider.SnapAlways
            Accessible.name: row.label

            background: Rectangle {
                x: slider.leftPadding
                y: slider.height / 2 - height / 2
                width: slider.availableWidth
                height: 4
                color: "#555861"
                Rectangle {
                    width: slider.visualPosition * parent.width
                    height: parent.height
                    color: "#c0c3c8"
                }
            }

            handle: Rectangle {
                x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
                y: slider.height / 2 - height / 2
                width: 22
                height: 22
                radius: 11
                color: slider.pressed ? "#aeb1ba" : Chloe.Theme.foreground
            }
        }

        Text {
            width: row.width * 0.14
            height: row.height
            text: slider.value.toFixed(0)
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.family: Chloe.Theme.thin
            font.weight: Font.Thin
            font.pixelSize: 40
            color: Chloe.Theme.foreground
        }
    }

    Column {
        anchors.fill: parent

        Item {
            width: parent.width
            height: root.height * 0.8

            Column {
                anchors.fill: parent
                anchors.margins: 40

                DurationRow {
                    id: focus
                    width: parent.width
                    height: parent.height / 3
                    label: "Duration"
                    minimum: 5
                    maximum: 90
                    value: settingsService.focusMinutes
                }
                DurationRow {
                    id: normalBreak
                    width: parent.width
                    height: parent.height / 3
                    label: "Break"
                    minimum: 1
                    maximum: 20
                    value: settingsService.breakMinutes
                }
                DurationRow {
                    id: extension
                    width: parent.width
                    height: parent.height / 3
                    label: "Long Break"
                    minimum: 5
                    maximum: 60
                    value: settingsService.extensionMinutes
                }
            }

            Text {
                visible: root.saveFailed
                anchors.bottom: parent.bottom
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Could not save Pomodoro settings."
                color: Chloe.Theme.foreground
                font.family: Chloe.Theme.thin
                font.pixelSize: 22
            }
        }

        Row {
            width: parent.width
            height: root.height * 0.2

            ChloeButton {
                width: parent.width / 2
                height: parent.height
                text: "Save"
                onClicked: {
                    if (settingsService.savePomodoro(focus.value, normalBreak.value, extension.value))
                        root.finished()
                    else
                        root.saveFailed = true
                }
            }
            ChloeButton {
                width: parent.width / 2
                height: parent.height
                text: "Cancel"
                onClicked: root.finished()
            }
        }
    }
}
