import QtQuick 2.15
import ".." as Chloe
import "../components"

Item {
    id: root
    objectName: "menuPage"
    signal homeRequested()
    signal moduleRequested(string module)

    PageHeader { id: header; width: parent.width; title: "Menu"; backText: "Home"; onBackRequested: root.homeRequested() }

    GridView {
        anchors.top: header.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 22
        cellWidth: Math.floor(width / 2)
        cellHeight: 164
        clip: true
        model: [
            { name: "Calendar", icon: "calendar", module: "calendar" },
            { name: "Pomodoro", icon: "timer", module: "pomodoro" },
            { name: "Tasks", icon: "tasks", module: "tasks" },
            { name: "Alarms", icon: "alarm", module: "alarms" }
        ]
        delegate: Item {
            width: GridView.view.cellWidth
            height: GridView.view.cellHeight
            ChloeButton {
                anchors.fill: parent
                anchors.margins: 8
                text: modelData.name
                glyph: modelData.icon
                variant: "secondary"
                secondaryFill: Chloe.Theme.pressed
                fontPixelSize: 31
                onClicked: root.moduleRequested(modelData.module)
            }
        }
    }
}
