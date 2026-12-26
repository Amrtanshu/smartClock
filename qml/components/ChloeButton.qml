import QtQuick 2.15
import QtQuick.Controls 2.15
import ".." as Chloe

Button {
    id: button
    property string variant: "ghost"
    property color secondaryFill: Chloe.Theme.surface
    property string glyph
    property string accessibleName: text
    property int fontPixelSize: Chloe.Theme.bodySize
    readonly property color ink: !enabled ? Chloe.Theme.secondaryText :
        variant === "primary" ? Chloe.Theme.accentInk : Chloe.Theme.foreground

    implicitHeight: Chloe.Theme.controlHeight
    implicitWidth: Math.max(48, naturalWidth + 28)
    text: ""
    padding: 6
    focusPolicy: Qt.StrongFocus
    Accessible.name: accessibleName
    readonly property real naturalWidth: title.implicitWidth + (glyph.length ? 22 + (text.length ? 7 : 0) : 0)

    background: Rectangle {
        radius: Chloe.Theme.radius
        opacity: button.enabled ? 1 : 0.48
        color: button.down ? (button.variant === "primary" ? Chloe.Theme.secondaryText : Chloe.Theme.pressed) :
               button.variant === "primary" ? Chloe.Theme.accent :
               button.variant === "secondary" ? button.secondaryFill :
               button.variant === "destructive" ? Chloe.Theme.destructive : "transparent"
        border.width: button.visualFocus ? 1 : 0
        border.color: button.variant === "primary" ? Chloe.Theme.accentInk : Chloe.Theme.accent
    }

    contentItem: Item {
        opacity: button.enabled ? 1 : 0.58
        Row {
            anchors.centerIn: parent
            spacing: button.text.length ? 7 : 0
            LineIcon {
                visible: button.glyph.length > 0
                width: 22; height: 22
                anchors.verticalCenter: parent.verticalCenter
                glyph: button.glyph
                ink: button.ink
            }
            Text {
                id: title
                anchors.verticalCenter: parent.verticalCenter
                text: button.text
                textFormat: Text.PlainText
                width: Math.min(implicitWidth, Math.max(0, button.availableWidth - (button.glyph.length ? 29 : 0)))
                elide: Text.ElideRight
                color: button.ink
                font.family: Chloe.Theme.medium
                font.weight: Chloe.Theme.textWeight
                font.pixelSize: button.fontPixelSize
            }
        }
    }
}
