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

        PageHeader {
            id: heading
            width: parent.width
            title: "Alarms"
            actionText: "Calendar wake-up"
            onBackRequested: root.closeRequested()
            onActionRequested: wakeup.open()
        }

        ListView {
            id: list
            objectName: "alarmList"
            anchors.top: heading.bottom
            anchors.bottom: actions.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: Chloe.Theme.margin
            anchors.rightMargin: Chloe.Theme.margin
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
                        onClicked: {
                            if (alarmManaged)
                                wakeup.open()
                            else
                                root.edit(alarmId)
                        }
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
                        const saved = alarmManaged
                            ? alarmService.configureWakeup(checked, alarmService.wakeupSettings.calendarId,
                                                           alarmService.wakeupSettings.title)
                            : alarmService.setEnabled(alarmId, checked)
                        if (!saved)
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

        PageFooter {
            id: actions
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Chloe.Theme.margin }
            ChloeButton {
                objectName: "addAlarm"
                anchors.centerIn: parent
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

                    PageHeader {
                        width: parent.width
                        title: root.editId ? "Edit Alarm" : "Add Alarm"
                        onBackRequested: root.editing = false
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
                        height: 44
                        text: root.weekdays === 0 ? "One time · no days selected" : "Repeat on selected days"
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        font.pixelSize: 24
                    }

                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: 444
                        height: 48
                        spacing: 4
                        Repeater {
                            model: ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"]
                            delegate: Rectangle {
                                width: 60
                                height: parent.height
                                color: "transparent"
                                Rectangle {
                                    anchors.centerIn: parent
                                    width: 52; height: 34; radius: 4
                                    color: root.weekdays & (1 << index) ? Chloe.Theme.accent : Chloe.Theme.pressed
                                }
                                AlarmText {
                                    anchors.centerIn: parent
                                    text: modelData
                                    color: root.weekdays & (1 << index) ? Chloe.Theme.accentInk : Chloe.Theme.foreground
                                    font.pixelSize: 20
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: root.weekdays = root.weekdays ^ (1 << index)
                                }
                            }
                        }
                    }

                }

                PageFooter {
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Chloe.Theme.margin }
                    ChloeButton {
                        anchors.centerIn: parent
                        width: 120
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
                        anchors.right: parent.right
                        visible: root.editId !== 0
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

    Popup {
        id: wakeup
        anchors.centerIn: Overlay.overlay
        width: 540
        modal: true
        closePolicy: Popup.CloseOnEscape
        background: Rectangle { color: Chloe.Theme.surface; radius: Chloe.Theme.radius }
        onAboutToShow: {
            enabledSwitch.checked = alarmService.wakeupSettings.enabled
            titleField.text = alarmService.wakeupSettings.title
            calendarBox.currentIndex = calendarBox.indexOfValue(alarmService.wakeupSettings.calendarId)
        }
        Connections {
            target: alarmService
            function onRingingChanged() { if (alarmService.ringing) wakeup.close() }
        }
        Connections {
            target: eventNotifications
            function onChanged() { if (eventNotifications.visible) wakeup.close() }
        }
        contentItem: Column {
            spacing: Chloe.Theme.margin
            Switch {
                id: enabledSwitch
                text: "Enable calendar wake-up"
                height: 48
                palette.windowText: Chloe.Theme.foreground
                palette.text: Chloe.Theme.foreground
            }
            ComboBox {
                id: calendarBox
                width: parent.width; height: 48
                model: calendarService.calendars
                textRole: "name"
                valueRole: "id"
                Accessible.name: "Sleep calendar"
            }
            TextField {
                id: titleField
                width: parent.width; height: 48
                placeholderText: "Sleep event title"
                Accessible.name: placeholderText
            }
            PageFooter {
                width: parent.width
                Row {
                    anchors.centerIn: parent
                    spacing: Chloe.Theme.spacing
                    ChloeButton { text: "Back"; onClicked: wakeup.close() }
                    ChloeButton {
                        text: "Save"
                        variant: "primary"
                        enabled: !enabledSwitch.checked || calendarBox.currentIndex >= 0
                        onClicked: {
                            if (alarmService.configureWakeup(enabledSwitch.checked, calendarBox.currentValue || alarmService.wakeupSettings.calendarId, titleField.text))
                                wakeup.close()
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
