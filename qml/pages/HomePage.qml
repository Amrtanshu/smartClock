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
        anchors.topMargin: -28
        spacing: 12

        Text {
            id: clockDigits
            objectName: "clockTime"
            text: clockService.time
            font.family: Chloe.Theme.medium
            font.weight: Chloe.Theme.textWeight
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
        anchors.topMargin: -60
        width: parent.width
        text: clockService.date
        horizontalAlignment: Text.AlignHCenter
        color: Chloe.Theme.foreground
        font.family: Chloe.Theme.medium
        font.pixelSize: 46
    }

    Item {
        anchors {
            left: parent.left
            right: parent.right
            top: date.bottom
            bottom: menu.top
            leftMargin: Chloe.Theme.margin
            rightMargin: Chloe.Theme.margin
        }
        Repeater {
            model: [
                { name: "NOW", title: calendarService.currentTitle, time: calendarService.currentTime },
                { name: "NEXT", title: calendarService.upcomingTitle, time: calendarService.upcomingTime }
            ]
            Column {
                x: index * (parent.width + 12) / 2
                width: (parent.width - 12) / 2
                anchors.verticalCenter: parent.verticalCenter
                visible: modelData.title.length > 0
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData.name
                    color: Chloe.Theme.secondaryText
                    font.family: Chloe.Theme.medium
                    font.pixelSize: 20
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData.title
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Chloe.Theme.foreground
                    font.family: Chloe.Theme.medium
                    font.pixelSize: 29
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData.time
                    elide: Text.ElideRight
                    color: Chloe.Theme.secondaryText
                    font.family: Chloe.Theme.medium
                    font.pixelSize: 20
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
        id: menu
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
