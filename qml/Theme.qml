pragma Singleton
import QtQuick 2.15

QtObject {
    readonly property int screenWidth: 800
    readonly property int screenHeight: 480
    readonly property color background: "#101216"
    readonly property color surface: "#1c1f24"
    readonly property color foreground: "#ffffff"
    readonly property color secondaryText: "#b8bec7"
    readonly property color pressed: "#272a31"
    readonly property color divider: "#343941"
    readonly property color accent: "#b8d3ec"
    readonly property color accentInk: "#111b26"
    readonly property color success: "#add8c4"
    readonly property color warning: "#ebcc91"
    readonly property color error: "#f1aaa4"
    readonly property color destructive: "#493133"
    readonly property string thin: thinFont.name
    readonly property string medium: mediumFont.name
    readonly property int displayWeight: Font.Thin
    readonly property int textWeight: Font.Medium
    readonly property int clockSize: 192
    readonly property int timerSize: 156
    readonly property int headingSize: 29
    readonly property int bodySize: 22
    readonly property int smallSize: 16
    readonly property int margin: 20
    readonly property int spacing: 10
    readonly property int controlHeight: 50
    readonly property int headerHeight: 62
    readonly property int radius: 5
    readonly property int shortAnimation: 90

    property FontLoader thinFont: FontLoader { source: "qrc:/fonts/Roboto-Thin.ttf" }
    property FontLoader mediumFont: FontLoader { source: "qrc:/fonts/Roboto-Medium.ttf" }
}
