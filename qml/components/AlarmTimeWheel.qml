import QtQuick 2.15
import QtQuick.Controls 2.15

Tumbler {
    id: wheel
    property bool zeroPadded: false
    visibleItemCount: 3

    delegate: AlarmText {
        opacity: Math.abs(Tumbler.displacement) < 0.5 ? 1 : 0.45
        text: typeof modelData === "number" ?
                  (wheel.zeroPadded ? ("0" + modelData).slice(-2) : modelData + 1) : modelData
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        font.pixelSize: 44
    }
}
