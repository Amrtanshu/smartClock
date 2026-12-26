import QtQuick 2.15
import ".." as Chloe

Item {
    id: root
    property string title
    property string backText: "Back"
    property string actionText
    property string actionIcon
    property Component headingContent
    signal backRequested()
    signal actionRequested()
    implicitHeight: Chloe.Theme.headerHeight

    ChloeButton {
        id: back
        x: 8
        anchors.verticalCenter: parent.verticalCenter
        width: 102
        text: root.backText
        glyph: "back"
        onClicked: root.backRequested()
    }

    Loader {
        anchors.left: back.right
        anchors.right: action.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: Chloe.Theme.spacing
        sourceComponent: root.headingContent ? root.headingContent : defaultHeading
    }

    Component {
        id: defaultHeading
        Text {
            text: root.title
            textFormat: Text.PlainText
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.family: Chloe.Theme.medium
            font.weight: Chloe.Theme.textWeight
            font.pixelSize: Chloe.Theme.headingSize
            color: Chloe.Theme.foreground
        }
    }

    ChloeButton {
        id: action
        anchors.right: parent.right
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        width: visible ? Math.max(102, implicitWidth) : 102
        visible: root.actionText.length > 0
        text: root.actionText
        glyph: root.actionIcon
        variant: "primary"
        onClicked: root.actionRequested()
    }

    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: Chloe.Theme.divider
    }
}
