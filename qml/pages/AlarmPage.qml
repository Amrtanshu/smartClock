import QtQuick 2.15
import QtQuick.Controls 2.15
import ".." as Chloe
import "../components"

Item {
    id: root
    objectName: "alarmPage"
    signal closeRequested()
    property bool editing: false
    property var editId: 0
    property int weekdays: 0
    property bool confirmDelete: false

    function edit(id) {
        const values = alarmService.editorValues(id)
        editId = id
        weekdays = values.weekdays
        confirmDelete = false
        editor.draft = values
        editing = true
    }

    Item {
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: alarmError.top }
        visible: !root.editing

        AlarmText {
            id: heading
            width: parent.width
            height: 68
            text: "Alarms"
            font.pixelSize: 49
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }

        ListView {
            id: list
            objectName: "alarmList"
            anchors.top: heading.bottom
            anchors.bottom: actions.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 26
            anchors.rightMargin: 26
            clip: true
            model: alarmService.alarms
            delegate: Item {
                width: list.width
                height: 80

                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 1
                    color: Chloe.Theme.pressed
                }

                Item {
                    width: parent.width - toggle.width - 10
                    height: parent.height

                    AlarmText {
                        id: time
                        width: implicitWidth
                        height: parent.height
                        text: alarmTime.slice(0, -3)
                        opacity: alarmEnabled ? 1 : 0.55
                        font.pixelSize: 43
                        verticalAlignment: Text.AlignVCenter
                    }
                    AlarmText {
                        anchors.left: time.right
                        anchors.leftMargin: 8
                        anchors.baseline: time.baseline
                        text: alarmTime.slice(-2)
                        font.pixelSize: 22
                        opacity: alarmEnabled ? 1 : 0.55
                    }

                    AlarmText {
                        anchors.left: parent.left
                        anchors.leftMargin: 215
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        text: alarmRecurrence
                        opacity: alarmEnabled ? 1 : 0.65
                        font.pixelSize: 23
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.edit(alarmId)
                    }
                }

                Switch {
                    id: toggle
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    width: 94
                    height: parent.height
                    checked: alarmEnabled
                    Accessible.name: "Enable alarm at " + alarmTime
                    onToggled: {
                        if (!alarmService.setEnabled(alarmId, checked))
                            checked = alarmEnabled
                    }
                    indicator: Rectangle {
                        anchors.centerIn: parent
                        width: 58
                        height: 28
                        radius: 14
                        border.color: Chloe.Theme.foreground
                        color: toggle.checked ? Chloe.Theme.accent : Chloe.Theme.background
                        Rectangle {
                            x: toggle.checked ? parent.width - width - 4 : 4
                            anchors.verticalCenter: parent.verticalCenter
                            width: 20
                            height: 20
                            radius: 10
                            color: Chloe.Theme.foreground
                        }
                    }
                }
            }
        }

        AlarmText {
            anchors.centerIn: list
            visible: list.count === 0
            text: "No alarms"
            font.pixelSize: 35
        }

        Row {
            id: actions
            anchors.bottom: parent.bottom
            width: parent.width
            height: 66
            ChloeButton {
                width: parent.width / 2
                height: parent.height
                text: "Back"
                glyph: "back"
                onClicked: root.closeRequested()
            }
            ChloeButton {
                objectName: "addAlarm"
                width: parent.width / 2
                height: parent.height
                text: "Add Alarm"
                variant: "primary"
                onClicked: root.edit(0)
            }
        }
    }

    Loader {
        id: editor
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: alarmError.top }
        active: root.editing
        property var draft: ({})
        sourceComponent: Component {
            Item {
                objectName: "alarmEditor"

                Column {
                    anchors.fill: parent

                    AlarmText {
                        width: parent.width
                        height: 48
                        text: root.editId ? "Edit Alarm" : "Add Alarm"
                        font.pixelSize: 38
                        horizontalAlignment: Text.AlignHCenter
                    }

                    Item {
                        width: parent.width
                        height: 198

                        Rectangle {
                            anchors.centerIn: parent
                            width: 515
                            height: 54
                            color: Chloe.Theme.pressed
                            radius: 4
                        }

                        Row {
                            anchors.centerIn: parent
                            width: 515
                            height: parent.height
                            AlarmTimeWheel {
                                id: hour
                                objectName: "alarmHour"
                                width: 165
                                height: parent.height
                                model: 12
                                currentIndex: editor.draft.hour - 1
                                Accessible.name: "Hour"
                            }
                            AlarmText {
                                text: ":"
                                width: 25
                                height: parent.height
                                font.pixelSize: 45
                                verticalAlignment: Text.AlignVCenter
                            }
                            AlarmTimeWheel {
                                id: minute
                                objectName: "alarmMinute"
                                width: 165
                                height: parent.height
                                model: 60
                                zeroPadded: true
                                currentIndex: editor.draft.minute
                                Accessible.name: "Minute"
                            }
                            AlarmTimeWheel {
                                id: period
                                objectName: "alarmPeriod"
                                width: 160
                                height: parent.height
                                model: ["AM", "PM"]
                                currentIndex: editor.draft.pm ? 1 : 0
                                Accessible.name: "AM or PM"
                            }
                        }
                    }

                    AlarmText {
                        width: parent.width
                        height: 61
                        text: root.weekdays === 0 ? "One time · no days selected" : "Repeat on selected days"
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        font.pixelSize: 24
                    }

                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: 700
                        height: 56
                        spacing: 4
                        Repeater {
                            model: ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"]
                            delegate: Rectangle {
                                width: 96
                                height: parent.height
                                radius: 4
                                color: root.weekdays & (1 << index) ? Chloe.Theme.accent : Chloe.Theme.pressed
                                AlarmText {
                                    anchors.centerIn: parent
                                    text: modelData
                                    color: root.weekdays & (1 << index) ? Chloe.Theme.accentInk : Chloe.Theme.foreground
                                    font.pixelSize: 28
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: root.weekdays = root.weekdays ^ (1 << index)
                                }
                            }
                        }
                    }

                    Row {
                        width: parent.width
                        height: 67
                        ChloeButton {
                            width: parent.width / (root.editId ? 3 : 2)
                            height: parent.height
                            text: "Cancel"
                            onClicked: root.editing = false
                        }
                        ChloeButton {
                            width: parent.width / (root.editId ? 3 : 2)
                            height: parent.height
                            text: "Save"
                            variant: "primary"
                            onClicked: {
                                if (alarmService.save(root.editId, hour.currentIndex + 1,
                                                      minute.currentIndex, period.currentIndex === 1,
                                                      root.weekdays))
                                    root.editing = false
                            }
                        }
                        ChloeButton {
                            visible: root.editId !== 0
                            width: parent.width / 3
                            height: parent.height
                            text: root.confirmDelete ? "Confirm delete" : "Delete"
                            variant: "destructive"
                            onClicked: {
                                if (!root.confirmDelete)
                                    root.confirmDelete = true
                                else if (alarmService.remove(root.editId))
                                    root.editing = false
                            }
                        }
                    }
                }
            }
        }
    }

    AlarmText {
        id: alarmError
        anchors.bottom: parent.bottom
        width: parent.width
        height: visible ? 24 : 0
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        visible: text.length > 0
        text: alarmService.error
        font.pixelSize: 19
        color: Chloe.Theme.error
    }
}
