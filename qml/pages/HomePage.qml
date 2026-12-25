import QtQuick 2.15
import ".." as Chloe
import "../components"

Item {
    id: root
    objectName: "homePage"
    signal menuRequested()

    Column {
        anchors.fill: parent

        Item {
            width: parent.width
            height: root.height * 4 / 11

            Text {
                objectName: "clockTime"
                width: parent.width * 0.75
                height: parent.height
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                text: clockService.time
                color: Chloe.Theme.foreground
                font.family: Chloe.Theme.thin
                font.weight: Font.Thin
                font.pixelSize: 200
            }

            Text {
                x: parent.width * 0.75
                width: parent.width * 0.25
                height: parent.height
                verticalAlignment: Text.AlignVCenter
                text: clockService.period
                color: Chloe.Theme.foreground
                font.family: Chloe.Theme.medium
                font.weight: Font.Medium
                font.pixelSize: 100
            }
        }

        Text {
            width: parent.width
            height: root.height * 3 / 11
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: clockService.date
            color: Chloe.Theme.foreground
            font.family: Chloe.Theme.thin
            font.weight: Font.Thin
            font.pixelSize: 60
        }

        Grid {
            width: parent.width
            height: root.height * 2 / 11
            columns: 3

            Repeater {
                model: ["Ongoing:", calendarService.currentTitle, calendarService.currentTime,
                        "Upcoming:", calendarService.upcomingTitle, calendarService.upcomingTime]

                Text {
                    width: root.width / 3
                    height: 40
                    text: modelData
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    color: Chloe.Theme.foreground
                    font.family: Chloe.Theme.thin
                    font.weight: Font.Thin
                    font.pixelSize: 40
                }
            }
        }

        ChloeButton {
            objectName: "menuButton"
            width: parent.width
            height: root.height * 2 / 11
            text: "Menu"
            onClicked: root.menuRequested()
        }
    }
}
