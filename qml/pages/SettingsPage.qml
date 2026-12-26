import QtQuick 2.15
import QtQuick.Controls 2.15
import ".." as Chloe
import "../components"

Item {
    id: root
    objectName: "pomodoroSettingsPage"
    signal finished()
    property bool saveFailed: false

    PageHeader {
        id: header
        width: parent.width
        height: implicitHeight
        title: "Pomodoro settings"
        onBackRequested: root.finished()
    }

    component DurationRow: Row {
        id: row
        property string label
        property alias value: slider.value
        property alias minimum: slider.from
        property alias maximum: slider.to

        Text {
            width: row.width * 0.25
            height: row.height
            text: row.label
            verticalAlignment: Text.AlignVCenter
            font.family: Chloe.Theme.thin
            font.weight: Font.Thin
            font.pixelSize: 23
            color: Chloe.Theme.foreground
        }

        ChloeButton {
            width: 53
            anchors.verticalCenter: parent.verticalCenter
            glyph: "minus"
            accessibleName: "Decrease " + row.label
            enabled: slider.value > slider.from
            onClicked: slider.decrease()
        }

        Slider {
            id: slider
            width: row.width - 106 - row.width * 0.43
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

        ChloeButton {
            width: 53
            anchors.verticalCenter: parent.verticalCenter
            glyph: "plus"
            accessibleName: "Increase " + row.label
            enabled: slider.value < slider.to
            onClicked: slider.increase()
        }

        Text {
            width: row.width * 0.18
            height: row.height
            text: slider.value.toFixed(0) + " min"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.family: Chloe.Theme.thin
            font.weight: Font.Thin
            font.pixelSize: 40
            color: Chloe.Theme.foreground
        }
    }

    Column {
        anchors { top: header.bottom; bottom: parent.bottom; left: parent.left; right: parent.right }

        Item {
            width: parent.width
            height: parent.height - 76

            Column {
                anchors.fill: parent
                anchors.margins: 40

                DurationRow {
                    id: focus
                    width: parent.width
                    height: parent.height / 3
                    label: "Focus"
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
                    label: "Long break"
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
            height: 58

            ChloeButton {
                width: parent.width / 2
                height: parent.height
                text: "Save"
                variant: "primary"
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
                variant: "secondary"
                onClicked: root.finished()
            }
        }
    }
}
