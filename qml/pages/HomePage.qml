import QtQuick 2.15
import ".." as Chloe
import "../components"

Item {
    id: root
    objectName: "homePage"
    signal menuRequested()

    Row {
        id: clock
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 19
        spacing: 16

        Text {
            id: clockDigits
            objectName: "clockTime"
            text: clockService.time
            font.family: Chloe.Theme.thin
            font.weight: Chloe.Theme.displayWeight
            font.pixelSize: Chloe.Theme.clockSize
            color: Chloe.Theme.foreground
        }
        Text {
            anchors.baseline: clockDigits.baseline
            text: clockService.period
            font.family: Chloe.Theme.medium
            font.weight: Chloe.Theme.textWeight
            font.pixelSize: 60
            color: Chloe.Theme.foreground
        }
    }

    Text {
        id: date
        anchors.top: clock.bottom
        anchors.topMargin: -8
        width: parent.width
        text: clockService.date
        horizontalAlignment: Text.AlignHCenter
        color: Chloe.Theme.secondaryText
        font.family: Chloe.Theme.medium
        font.pixelSize: 37
    }

    Item {
        anchors { left: parent.left; right: parent.right; top: date.bottom; margins: Chloe.Theme.margin }
        height: 70
        Repeater {
            model: [
                { name: "NOW", title: calendarService.currentTitle, time: calendarService.currentTime },
                { name: "NEXT", title: calendarService.upcomingTitle, time: calendarService.upcomingTime }
            ]
            Item {
                x: index * (parent.width + 12) / 2
                width: (parent.width - 12) / 2
                height: 70
                visible: modelData.title.length > 0
                Text {
                    y: 0
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData.name
                    color: Chloe.Theme.secondaryText
                    font.family: Chloe.Theme.medium
                    font.pixelSize: Chloe.Theme.smallSize
                }
                Text {
                    y: 18
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData.title
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Chloe.Theme.foreground
                    font.family: Chloe.Theme.medium
                    font.pixelSize: 22
                }
                Text {
                    y: 46
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData.time
                    color: Chloe.Theme.secondaryText
                    font.family: Chloe.Theme.medium
                    font.pixelSize: Chloe.Theme.smallSize
                }
            }
        }
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: Chloe.Theme.margin
        anchors.top: parent.top
        anchors.topMargin: Chloe.Theme.margin
        spacing: 7
        visible: alarmService.nextAlarm.length > 0
        LineIcon { glyph: "alarm"; width: 19; height: 19; ink: Chloe.Theme.secondaryText }
        Text {
            text: alarmService.nextAlarm
            color: Chloe.Theme.secondaryText
            font.family: Chloe.Theme.medium
            font.pixelSize: Chloe.Theme.smallSize
        }
    }

    ChloeButton {
        objectName: "menuButton"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Chloe.Theme.margin
        height: 46
        width: 134
        text: "Menu"
        glyph: "menu"
        onClicked: root.menuRequested()
    }
}
