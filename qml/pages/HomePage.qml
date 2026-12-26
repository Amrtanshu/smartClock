import QtQuick 2.15
import ".." as Chloe
import "../components"

Item {
    id: root
    objectName: "homePage"
    signal menuRequested()

    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 8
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
        y: 231
        width: parent.width
        text: clockService.date
        horizontalAlignment: Text.AlignHCenter
        color: Chloe.Theme.secondaryText
        font.family: Chloe.Theme.medium
        font.pixelSize: 29
    }

    Column {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 26
        y: 291
        spacing: 4
        Repeater {
            model: [
                { name: "NOW", title: calendarService.currentTitle, time: calendarService.currentTime },
                { name: "NEXT", title: calendarService.upcomingTitle, time: calendarService.upcomingTime }
            ]
            Item {
                width: parent.width
                height: 54
                visible: modelData.title.length > 0
                Text {
                    y: 6
                    width: 75
                    text: modelData.name
                    color: Chloe.Theme.secondaryText
                    font.family: Chloe.Theme.medium
                    font.pixelSize: Chloe.Theme.smallSize
                }
                Text {
                    x: 76
                    width: parent.width - x
                    text: modelData.title
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Chloe.Theme.foreground
                    font.family: Chloe.Theme.medium
                    font.pixelSize: 24
                }
                Text {
                    x: 76; y: 29
                    text: modelData.time
                    color: Chloe.Theme.secondaryText
                    font.family: Chloe.Theme.medium
                    font.pixelSize: Chloe.Theme.smallSize
                }
            }
        }
    }

    Row {
        anchors.left: parent.left
        anchors.leftMargin: 26
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 19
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
        anchors.bottomMargin: 9
        width: 134
        text: "Menu"
        glyph: "menu"
        onClicked: root.menuRequested()
    }
}
