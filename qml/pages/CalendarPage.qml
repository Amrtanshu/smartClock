import QtQuick 2.15
import ".." as Chloe
import "../components"

Item {
    id: root
    objectName: "calendarPage"
    signal homeRequested()

    Column {
        anchors.fill: parent
        anchors.margins: 10

        Text {
            objectName: "calendarDate"
            width: parent.width
            height: 76
            text: calendarService.selectedDate
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: Chloe.Theme.foreground
            font.family: Chloe.Theme.thin
            font.weight: Font.Thin
            font.pixelSize: 40
        }

        Item {
            width: parent.width
            height: parent.height - 152

            Text {
                id: status
                width: parent.width
                height: visible ? implicitHeight + 12 : 0
                visible: text.length > 0
                text: calendarService.calendarStatus
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                color: Chloe.Theme.foreground
                font.family: Chloe.Theme.thin
                font.weight: Font.Thin
                font.pixelSize: 24
            }

            ListView {
                id: list
                objectName: "calendarList"
                anchors.top: status.bottom
                anchors.bottom: parent.bottom
                width: parent.width
                clip: true
                spacing: 10
                model: calendarService.dayModel
                Connections {
                    target: calendarService
                    function onDateChanged() { list.positionViewAtBeginning() }
                }
                delegate: Row {
                    width: ListView.view.width
                    height: 50

                    Text {
                        width: parent.width * 0.55
                        height: parent.height
                        text: eventTitle
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        color: Chloe.Theme.foreground
                        font.family: Chloe.Theme.thin
                        font.weight: Font.Thin
                        font.pixelSize: 40
                    }

                    Text {
                        width: parent.width * 0.45
                        height: parent.height
                        text: eventTime
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        color: Chloe.Theme.foreground
                        font.family: Chloe.Theme.thin
                        font.weight: Font.Thin
                        font.pixelSize: 40
                    }
                }
            }
        }

        Row {
            width: parent.width
            height: 76

            ChloeButton {
                width: parent.width / 4
                height: parent.height
                text: "Home"
                onClicked: root.homeRequested()
            }
            ChloeButton {
                width: parent.width / 4
                height: parent.height
                text: "Previous"
                onClicked: calendarService.previousDay()
            }
            ChloeButton {
                width: parent.width / 4
                height: parent.height
                text: "Today"
                onClicked: calendarService.today()
            }
            ChloeButton {
                width: parent.width / 4
                height: parent.height
                text: "Next"
                onClicked: calendarService.nextDay()
            }
        }
    }
}
