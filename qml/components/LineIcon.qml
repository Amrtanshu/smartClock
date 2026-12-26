import QtQuick 2.15

Canvas {
    id: root
    property string glyph
    property color ink: "white"
    implicitWidth: 24
    implicitHeight: 24
    onGlyphChanged: requestPaint()
    onInkChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    onPaint: {
        const c = getContext("2d")
        c.reset()
        c.scale(width / 24, height / 24)
        c.strokeStyle = root.ink
        c.lineWidth = 1.6
        c.lineCap = "round"
        c.lineJoin = "round"
        c.beginPath()
        function line(points) {
            c.moveTo(points[0], points[1])
            for (var i = 2; i < points.length; i += 2) c.lineTo(points[i], points[i+1])
        }
        function circle(x, y, r) { c.moveTo(x+r,y); c.arc(x,y,r,0,Math.PI*2) }
        switch (glyph) {
        case "back": line([14,5,7,12,14,19]); line([7,12,21,12]); break
        case "previous": line([15,5,8,12,15,19]); break
        case "next": line([9,5,16,12,9,19]); break
        case "calendar": c.rect(3,5,18,16); line([3,10,21,10]); line([7,3,7,7]); line([17,3,17,7]); break
        case "tasks": line([3,6,5,8,8,4]); line([11,7,21,7]); line([3,16,5,18,8,14]); line([11,17,21,17]); break
        case "timer": circle(12,14,7); line([12,7,12,3]); line([9,3,15,3]); line([12,14,12,10]); break
        case "alarm": circle(12,13,7); line([12,9,12,13,15,14]); line([4,3,2,6]); line([20,3,22,6]); line([7,19,5,22]); line([17,19,19,22]); break
        case "trash": line([4,7,20,7]); line([8,7,8,4,16,4,16,7]); line([6,7,7,21,17,21,18,7]); line([10,10,10,17]); line([14,10,14,17]); break
        case "plus": line([5,12,19,12]); line([12,5,12,19]); break
        case "minus": line([5,12,19,12]); break
        case "menu": line([4,6,20,6]); line([4,12,20,12]); line([4,18,20,18]); break
        case "refresh": c.arc(12,12,7,-0.4,5.2); line([18,3,18,9,23,9]); break
        case "settings": line([4,6,20,6]); line([4,12,20,12]); line([4,18,20,18]); circle(9,6,2); circle(16,12,2); circle(11,18,2); break
        }
        c.stroke()
    }
}
