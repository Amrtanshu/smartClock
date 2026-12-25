pragma Singleton
import QtQuick 2.15

QtObject {
    readonly property int screenWidth: 800
    readonly property int screenHeight: 480
    readonly property color background: "#101216"
    readonly property color foreground: "#ffffff"
    readonly property color pressed: "#272a31"
    readonly property string thin: thinFont.name
    readonly property string medium: mediumFont.name

    property FontLoader thinFont: FontLoader { source: "qrc:/fonts/Roboto-Thin.ttf" }
    property FontLoader mediumFont: FontLoader { source: "qrc:/fonts/Roboto-Medium.ttf" }
}
