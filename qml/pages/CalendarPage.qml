import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import ".." as Chloe
import "../components"

Item {
    id: root
    signal homeRequested()
    property int monthOffset: 0
    property string dateLabel: calendarService.selectedDate
    readonly property bool interrupted: alarmService.ringing || eventNotifications.visible

    onInterruptedChanged: {
        if (interrupted) {
            picker.suspended = picker.visible
            preferences.suspended = preferences.visible
            if (picker.suspended)
                picker.close()
            if (preferences.suspended)
                preferences.close()
        } else {
            if (picker.suspended) {
                picker.suspended = false
                picker.open()
            }
            if (preferences.suspended) {
                preferences.suspended = false
                preferences.open()
            }
        }
    }

    PageHeader {
        id: header
        width: parent.width
        height: implicitHeight
        title: "Calendar"
        actionText: "Calendars"
        actionIcon: "settings"
        onBackRequested: root.homeRequested()
        onActionRequested: preferences.open()
    }

    Text {
        id: status
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Chloe.Theme.margin }
        height: visible ? 20 : 0
        visible: text.length > 0
        text: calendarService.calendarStatus
        textFormat: Text.PlainText
        elide: Text.ElideRight
        font.pixelSize: 15
        color: calendarService.staleData ? Chloe.Theme.warning : Chloe.Theme.secondaryText
    }

    ListView {
        id: calendars
        anchors { top: header.bottom; bottom: status.top; left: parent.left; margins: Chloe.Theme.margin }
        width: 192
        clip: true
        spacing: 4
        model: [{id: "", name: "All Calendars"}].concat(calendarService.calendars)
        delegate: ChloeButton {
            width: ListView.view.width - 6
            height: 54
            variant: calendarService.selectedCalendar === modelData.id ? "primary" : "ghost"
            fontPixelSize: 17
            text: modelData.name
            onClicked: calendarService.chooseCalendar(modelData.id)
        }
        ScrollBar.vertical: ScrollBar {}
    }

    ColumnLayout {
        anchors { left: calendars.right; right: parent.right; top: header.bottom; bottom: status.top; margins: Chloe.Theme.margin }
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            ChloeButton { glyph: "previous"; accessibleName: "Previous day"; onClicked: calendarService.previousDay() }
            ChloeButton {
                Layout.fillWidth: true
                text: root.dateLabel
                fontPixelSize: 20
                accessibleName: "Select date, " + text
                onClicked: { root.monthOffset = 0; picker.open() }
            }
            ChloeButton { glyph: "next"; accessibleName: "Next day"; onClicked: calendarService.nextDay() }
            ChloeButton { text: "Today"; variant: "secondary"; fontPixelSize: 18; onClicked: calendarService.today() }
        }

        ListView {
            id: agenda
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: calendarService.dayModel
            section.property: "eventSection"
            section.delegate: Text {
                width: agenda.width
                height: 27
                verticalAlignment: Text.AlignVCenter
                text: section
                color: Chloe.Theme.secondaryText
                font.pixelSize: 15
            }
            delegate: Item {
                width: agenda.width - 10
                height: Math.max(66, details.height + 18)
                Rectangle {
                    width: 3
                    height: parent.height - 14
                    anchors.verticalCenter: parent.verticalCenter
                    visible: eventState === 1
                    color: Chloe.Theme.success
                }
                Column {
                    id: details
                    x: 12
                    width: parent.width - x - 6
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 4
                    Text {
                        width: parent.width
                        text: eventTitle
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        color: eventState < 0 ? Chloe.Theme.secondaryText : Chloe.Theme.foreground
                        font.family: Chloe.Theme.medium
                        font.pixelSize: Chloe.Theme.bodySize
                    }
                    Text {
                        width: parent.width
                        text: (eventAllDay ? "" : eventTime) +
                              (calendarService.selectedCalendar === "" && eventCalendar
                               ? (eventAllDay ? "" : "  ·  ") + eventCalendar : "")
                        visible: text.length > 0
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: eventState === 1 ? Chloe.Theme.success : Chloe.Theme.secondaryText
                        font.pixelSize: 16
                    }
                }
                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Chloe.Theme.divider }
            }
            ScrollBar.vertical: ScrollBar {}
            Text {
                anchors.centerIn: parent
                visible: agenda.count === 0
                text: "No events for this day"
                color: Chloe.Theme.secondaryText
                font.pixelSize: 22
            }
        }
    }

    Popup {
        id: picker
        property bool suspended: false
        anchors.centerIn: Overlay.overlay
        width: 510; height: 426
        modal: true
        background: Rectangle { color: Chloe.Theme.surface; radius: Chloe.Theme.radius }
        contentItem: ColumnLayout {
            spacing: 0
            RowLayout {
                ChloeButton { glyph: "previous"; accessibleName: "Previous month"; onClicked: --root.monthOffset }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: { root.dateLabel; return calendarService.monthTitle(root.monthOffset) }
                    color: Chloe.Theme.foreground
                    font.pixelSize: 23
                }
                ChloeButton { glyph: "next"; accessibleName: "Next month"; onClicked: ++root.monthOffset }
            }
            GridLayout {
                columns: 7
                rowSpacing: 0
                columnSpacing: 3
                Layout.fillWidth: true
                Repeater {
                    model: ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"]
                    Text {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: modelData
                        color: Chloe.Theme.secondaryText
                        font.pixelSize: 14
                    }
                }
                Repeater {
                    model: { root.dateLabel; return calendarService.monthDays(root.monthOffset) }
                    ChloeButton {
                        Layout.fillWidth: true
                        height: 44
                        text: modelData.text
                        accessibleName: modelData.iso
                        variant: modelData.selected ? "primary" : "ghost"
                        opacity: modelData.inMonth ? 1 : 0.58
                        onClicked: { calendarService.chooseDate(modelData.iso); picker.close() }
                    }
                }
            }
            ChloeButton { Layout.alignment: Qt.AlignHCenter; text: "Cancel"; onClicked: picker.close() }
        }
    }

    Popup {
        id: preferences
        property bool suspended: false
        anchors.centerIn: Overlay.overlay
        width: 608; height: 400
        modal: true
        background: Rectangle { color: Chloe.Theme.surface; radius: Chloe.Theme.radius }
        contentItem: ColumnLayout {
            Text {
                text: "Calendar preferences"
                color: Chloe.Theme.foreground
                font.pixelSize: 24
            }
            ListView {
                id: options
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: calendarService.calendars
                delegate: RowLayout {
                    width: options.width - 12
                    height: 60
                    Text {
                        Layout.fillWidth: true
                        text: modelData.name
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        elide: Text.ElideRight
                        maximumLineCount: 2
                        color: Chloe.Theme.foreground
                        font.pixelSize: 18
                    }
                    ChloeButton {
                        Layout.preferredWidth: 126
                        text: modelData.home ? "Home on" : "Home off"
                        variant: modelData.home ? "primary" : "secondary"
                        fontPixelSize: 16
                        onClicked: calendarService.setPreferences(modelData.id, !modelData.home, modelData.notify)
                    }
                    ChloeButton {
                        Layout.preferredWidth: 126
                        text: modelData.notify ? "Alerts on" : "Alerts off"
                        variant: modelData.notify ? "primary" : "secondary"
                        fontPixelSize: 16
                        onClicked: calendarService.setPreferences(modelData.id, modelData.home, !modelData.notify)
                    }
                }
                ScrollBar.vertical: ScrollBar {}
            }
            ChloeButton { Layout.alignment: Qt.AlignRight; text: "Done"; onClicked: preferences.close() }
        }
    }
}
