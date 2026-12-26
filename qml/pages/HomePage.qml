import QtQuick 2.15
import ".." as Chloe
import "../components"

Item {
    id: root
    objectName: "homePage"
    signal menuRequested()

    FontLoader { id: clockFont; source: "qrc:/fonts/RobotoCondensed-Regular.ttf" }

    Row {
        id: clock
        anchors.horizontalCenter: parent.horizontalCenter
        // Align the visible glyphs, since the font's line box includes extra whitespace.
        y: 16 - scale * (clockDigits.baselineOffset + clockInk.tightBoundingRect.y)
        scale: Math.min(1, (root.width - 2 * Chloe.Theme.margin) / Math.max(1, implicitWidth))
        readonly property real inkBottom: y + scale * (clockDigits.baselineOffset +
                                                       clockInk.tightBoundingRect.y + clockInk.tightBoundingRect.height)
        transformOrigin: Item.Top
        spacing: 12

        Text {
            id: clockDigits
            objectName: "clockTime"
            text: clockService.time
            font.family: clockFont.name
            font.weight: Font.Normal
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

    TextMetrics {
        id: clockInk
        font: clockDigits.font
        text: clockDigits.text
    }

    TextMetrics {
        id: dateInk
        font: date.font
        text: date.text
    }

    Text {
        id: date
        y: (clock.inkBottom + calendar.y + eventLabelFont.ascent + eventLabelInk.tightBoundingRect.y) / 2 - baselineOffset -
           dateInk.tightBoundingRect.y - dateInk.tightBoundingRect.height / 2
        width: parent.width
        text: clockService.date
        horizontalAlignment: Text.AlignHCenter
        color: Chloe.Theme.foreground
        font.family: Chloe.Theme.thin
        font.weight: Chloe.Theme.displayWeight
        font.pixelSize: 60
    }

    FontMetrics {
        id: eventLabelFont
        font.family: Chloe.Theme.medium
        font.pixelSize: 20
    }

    TextMetrics {
        id: eventLabelInk
        font: eventLabelFont.font
        text: "NOW"
    }

    Row {
        id: calendar
        anchors {
            left: parent.left
            right: parent.right
            bottom: menu.top
            bottomMargin: 4
            leftMargin: Chloe.Theme.margin
            rightMargin: Chloe.Theme.margin
        }
        spacing: 12
        Repeater {
            model: [
                { name: "NOW", title: calendarService.currentTitle, time: calendarService.currentTime },
                { name: "NEXT", title: calendarService.upcomingTitle, time: calendarService.upcomingTime }
            ]
            Column {
                width: (calendar.width - calendar.spacing) / 2
                opacity: modelData.title.length > 0 ? 1 : 0
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData.name
                    color: Chloe.Theme.secondaryText
                    font: eventLabelFont.font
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
