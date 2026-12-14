import QtQuick
import Olkha.UI

Canvas {
    id: root
    property string name: "circle"
    property color iconColor: Theme.textPrimary
    property int size: 16

    width: size
    height: size
    implicitWidth: size
    implicitHeight: size
    renderStrategy: Canvas.Cooperative

    onNameChanged: requestPaint()
    onIconColorChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    onPaint: {
        var ctx = getContext("2d")
        ctx.reset()
        var s = Math.min(width, height) / 24.0
        ctx.scale(s, s)
        ctx.strokeStyle = root.iconColor.toString()
        ctx.fillStyle = root.iconColor.toString()
        ctx.lineWidth = 2.0
        ctx.lineCap = "round"
        ctx.lineJoin = "round"

        ctx.beginPath()
        if (name === "map") {
            ctx.rect(3, 4, 18, 16)
            ctx.moveTo(9, 4); ctx.lineTo(9, 20)
            ctx.moveTo(15, 4); ctx.lineTo(15, 20)
            ctx.moveTo(3, 10); ctx.lineTo(21, 10)
        } else if (name === "grid") {
            ctx.rect(3, 3, 7, 7)
            ctx.rect(14, 3, 7, 7)
            ctx.rect(3, 14, 7, 7)
            ctx.rect(14, 14, 7, 7)
        } else if (name === "gantt") {
            ctx.moveTo(4, 5); ctx.lineTo(4, 19)
            ctx.rect(7, 5, 9, 3)
            ctx.rect(11, 10.5, 9, 3)
            ctx.rect(7, 16, 7, 3)
        } else if (name === "calendar") {
            ctx.rect(3, 5, 18, 16)
            ctx.moveTo(16, 3); ctx.lineTo(16, 7)
            ctx.moveTo(8, 3); ctx.lineTo(8, 7)
            ctx.moveTo(3, 10); ctx.lineTo(21, 10)
        } else if (name === "sparkles") {
            ctx.moveTo(12, 3); ctx.lineTo(14.2, 9.8); ctx.lineTo(21, 12); ctx.lineTo(14.2, 14.2); ctx.lineTo(12, 21); ctx.lineTo(9.8, 14.2); ctx.lineTo(3, 12); ctx.lineTo(9.8, 9.8); ctx.closePath()
        } else if (name === "utensils") {
            ctx.moveTo(4, 3); ctx.lineTo(4, 11); ctx.moveTo(8, 3); ctx.lineTo(8, 11); ctx.moveTo(4, 7); ctx.lineTo(8, 7); ctx.moveTo(6, 11); ctx.lineTo(6, 21)
            ctx.moveTo(16, 3); ctx.lineTo(16, 21); ctx.moveTo(16, 3); ctx.lineTo(19, 6); ctx.lineTo(19, 12); ctx.lineTo(16, 12)
        } else if (name === "chart") {
            ctx.moveTo(4, 20); ctx.lineTo(20, 20)
            ctx.rect(6, 11, 3, 9)
            ctx.rect(11, 6, 3, 14)
            ctx.rect(16, 14, 3, 6)
        } else if (name === "sun") {
            ctx.arc(12, 12, 4, 0, Math.PI * 2)
            ctx.moveTo(12, 2); ctx.lineTo(12, 5)
            ctx.moveTo(12, 19); ctx.lineTo(12, 22)
            ctx.moveTo(2, 12); ctx.lineTo(5, 12)
            ctx.moveTo(19, 12); ctx.lineTo(22, 12)
            ctx.moveTo(4.9, 4.9); ctx.lineTo(7.0, 7.0)
            ctx.moveTo(17.0, 17.0); ctx.lineTo(19.1, 19.1)
            ctx.moveTo(19.1, 4.9); ctx.lineTo(17.0, 7.0)
            ctx.moveTo(7.0, 17.0); ctx.lineTo(4.9, 19.1)
        } else if (name === "moon") {
            ctx.arc(13, 12, 7, 0.3 * Math.PI, 1.45 * Math.PI)
            ctx.arc(16, 9, 6, 1.35 * Math.PI, 0.4 * Math.PI, true)
        } else if (name === "refresh") {
            ctx.arc(12, 12, 8, 0.2 * Math.PI, 1.75 * Math.PI)
            ctx.moveTo(16, 4); ctx.lineTo(20, 4); ctx.lineTo(20, 8)
        } else if (name === "plus") {
            ctx.moveTo(12, 5); ctx.lineTo(12, 19)
            ctx.moveTo(5, 12); ctx.lineTo(19, 12)
        } else if (name === "minus") {
            ctx.moveTo(5, 12); ctx.lineTo(19, 12)
        } else if (name === "check") {
            ctx.moveTo(4, 12.5); ctx.lineTo(9.5, 18); ctx.lineTo(20, 6.5)
        } else if (name === "close") {
            ctx.moveTo(6, 6); ctx.lineTo(18, 18)
            ctx.moveTo(18, 6); ctx.lineTo(6, 18)
        } else if (name === "trash") {
            ctx.moveTo(4, 7); ctx.lineTo(20, 7)
            ctx.rect(6, 7, 12, 13)
            ctx.moveTo(9, 4); ctx.lineTo(15, 4)
            ctx.moveTo(10, 11); ctx.lineTo(10, 17)
            ctx.moveTo(14, 11); ctx.lineTo(14, 17)
        } else if (name === "search") {
            ctx.arc(11, 11, 6.5, 0, Math.PI * 2)
            ctx.moveTo(16, 16); ctx.lineTo(21, 21)
        } else if (name === "clock") {
            ctx.arc(12, 12, 9, 0, Math.PI * 2)
            ctx.moveTo(12, 7); ctx.lineTo(12, 12); ctx.lineTo(16, 14)
        } else if (name === "hourglass") {
            ctx.moveTo(6, 3); ctx.lineTo(18, 3)
            ctx.moveTo(6, 21); ctx.lineTo(18, 21)
            ctx.moveTo(7, 3); ctx.lineTo(17, 21)
            ctx.moveTo(17, 3); ctx.lineTo(7, 21)
        } else if (name === "users") {
            ctx.arc(9, 8, 3.5, 0, Math.PI * 2)
            ctx.moveTo(3, 19); ctx.quadraticCurveTo(9, 14, 15, 19)
            ctx.moveTo(16, 6); ctx.quadraticCurveTo(19.5, 8, 16, 11)
            ctx.moveTo(16, 14.5); ctx.quadraticCurveTo(20, 16, 21, 19)
        } else if (name === "user") {
            ctx.arc(12, 8, 4, 0, Math.PI * 2)
            ctx.moveTo(4, 20); ctx.quadraticCurveTo(12, 14, 20, 20)
        } else if (name === "edit") {
            ctx.moveTo(4, 20); ctx.lineTo(8, 19); ctx.lineTo(19, 8); ctx.lineTo(16, 5); ctx.lineTo(5, 16); ctx.closePath()
        } else if (name === "receipt") {
            ctx.rect(5, 3, 14, 18)
            ctx.moveTo(8, 8); ctx.lineTo(16, 8)
            ctx.moveTo(8, 12); ctx.lineTo(16, 12)
            ctx.moveTo(8, 16); ctx.lineTo(13, 16)
        } else if (name === "credit-card") {
            ctx.rect(3, 5, 18, 14)
            ctx.moveTo(3, 10); ctx.lineTo(21, 10)
            ctx.moveTo(7, 15); ctx.lineTo(11, 15)
        } else if (name === "download") {
            ctx.moveTo(12, 4); ctx.lineTo(12, 15)
            ctx.moveTo(8, 11); ctx.lineTo(12, 15); ctx.lineTo(16, 11)
            ctx.moveTo(4, 19); ctx.lineTo(20, 19)
        } else if (name === "upload") {
            ctx.moveTo(12, 15); ctx.lineTo(12, 4)
            ctx.moveTo(8, 8); ctx.lineTo(12, 4); ctx.lineTo(16, 8)
            ctx.moveTo(4, 19); ctx.lineTo(20, 19)
        } else if (name === "image") {
            ctx.rect(3, 4, 18, 16)
            ctx.moveTo(10, 9.5); ctx.arc(8.5, 9.5, 1.5, 0, Math.PI * 2)
            ctx.moveTo(21, 15); ctx.lineTo(16, 10.5); ctx.lineTo(7, 19.5)
        } else if (name === "chevron-left") {
            ctx.moveTo(15, 6); ctx.lineTo(9, 12); ctx.lineTo(15, 18)
        } else if (name === "chevron-right") {
            ctx.moveTo(9, 6); ctx.lineTo(15, 12); ctx.lineTo(9, 18)
        } else if (name === "panel-left") {
            ctx.rect(3, 4, 18, 16)
            ctx.moveTo(9, 4); ctx.lineTo(9, 20)
        } else if (name === "maximize") {
            ctx.moveTo(8, 3); ctx.lineTo(3, 3); ctx.lineTo(3, 8)
            ctx.moveTo(16, 3); ctx.lineTo(21, 3); ctx.lineTo(21, 8)
            ctx.moveTo(8, 21); ctx.lineTo(3, 21); ctx.lineTo(3, 16)
            ctx.moveTo(16, 21); ctx.lineTo(21, 21); ctx.lineTo(21, 16)
        } else if (name === "minimize") {
            ctx.moveTo(3, 8); ctx.lineTo(8, 8); ctx.lineTo(8, 3)
            ctx.moveTo(21, 8); ctx.lineTo(16, 8); ctx.lineTo(16, 3)
            ctx.moveTo(3, 16); ctx.lineTo(8, 16); ctx.lineTo(8, 21)
            ctx.moveTo(21, 16); ctx.lineTo(16, 16); ctx.lineTo(16, 21)
        } else if (name === "leaf") {
            ctx.moveTo(5, 19)
            ctx.quadraticCurveTo(5, 6, 19, 5)
            ctx.quadraticCurveTo(18, 19, 5, 19)
            ctx.moveTo(5, 19); ctx.lineTo(14, 10)
        } else if (name === "lock") {
            ctx.rect(5, 11, 14, 10)
            ctx.moveTo(8, 11); ctx.lineTo(8, 7)
            ctx.arc(12, 7, 4, Math.PI, 0, false)
            ctx.lineTo(16, 11)
        } else if (name === "shield") {
            ctx.moveTo(12, 3)
            ctx.lineTo(19, 6)
            ctx.lineTo(19, 12)
            ctx.quadraticCurveTo(19, 18, 12, 21)
            ctx.quadraticCurveTo(5, 18, 5, 12)
            ctx.lineTo(5, 6)
            ctx.closePath()
        } else if (name === "settings") {
            ctx.arc(12, 12, 3.5, 0, Math.PI * 2)
            ctx.moveTo(12, 2.5); ctx.lineTo(12, 5.5)
            ctx.moveTo(12, 18.5); ctx.lineTo(12, 21.5)
            ctx.moveTo(2.5, 12); ctx.lineTo(5.5, 12)
            ctx.moveTo(18.5, 12); ctx.lineTo(21.5, 12)
            ctx.moveTo(5.3, 5.3); ctx.lineTo(7.4, 7.4)
            ctx.moveTo(16.6, 16.6); ctx.lineTo(18.7, 18.7)
            ctx.moveTo(18.7, 5.3); ctx.lineTo(16.6, 7.4)
            ctx.moveTo(7.4, 16.6); ctx.lineTo(5.3, 18.7)
        } else if (name === "waves") {
            ctx.moveTo(3, 8); ctx.quadraticCurveTo(6, 5, 9, 8); ctx.quadraticCurveTo(12, 11, 15, 8); ctx.quadraticCurveTo(18, 5, 21, 8)
            ctx.moveTo(3, 15); ctx.quadraticCurveTo(6, 12, 9, 15); ctx.quadraticCurveTo(12, 18, 15, 15); ctx.quadraticCurveTo(18, 12, 21, 15)
        } else if (name === "flame") {
            ctx.moveTo(12, 3)
            ctx.quadraticCurveTo(18, 8, 17, 14)
            ctx.quadraticCurveTo(17, 20, 12, 21)
            ctx.quadraticCurveTo(7, 20, 7, 14)
            ctx.quadraticCurveTo(7, 9, 12, 3)
        } else if (name === "sofa") {
            ctx.rect(5, 7, 14, 7)
            ctx.rect(3, 11, 18, 6)
            ctx.moveTo(6, 17); ctx.lineTo(6, 20)
            ctx.moveTo(18, 17); ctx.lineTo(18, 20)
        } else if (name === "plug") {
            ctx.moveTo(9, 3); ctx.lineTo(9, 8)
            ctx.moveTo(15, 3); ctx.lineTo(15, 8)
            ctx.rect(7, 8, 10, 6)
            ctx.moveTo(12, 14); ctx.lineTo(12, 21)
        } else if (name === "volume-x") {
            ctx.moveTo(4, 9); ctx.lineTo(8, 9); ctx.lineTo(13, 5); ctx.lineTo(13, 19); ctx.lineTo(8, 15); ctx.lineTo(4, 15); ctx.closePath()
            ctx.moveTo(16, 9); ctx.lineTo(21, 15)
            ctx.moveTo(21, 9); ctx.lineTo(16, 15)
        } else if (name === "crown") {
            ctx.moveTo(4, 18); ctx.lineTo(20, 18)
            ctx.moveTo(4, 15); ctx.lineTo(5, 7); ctx.lineTo(9.5, 11.5); ctx.lineTo(12, 5); ctx.lineTo(14.5, 11.5); ctx.lineTo(19, 7); ctx.lineTo(20, 15); ctx.closePath()
        } else if (name === "ban") {
            ctx.arc(12, 12, 8.5, 0, Math.PI * 2)
            ctx.moveTo(6.2, 6.2); ctx.lineTo(17.8, 17.8)
        } else if (name === "alert") {
            ctx.moveTo(12, 4); ctx.lineTo(21, 19); ctx.lineTo(3, 19); ctx.closePath()
            ctx.moveTo(12, 10); ctx.lineTo(12, 14)
            ctx.moveTo(12, 16.8); ctx.lineTo(12.05, 16.8)
        } else if (name === "database") {
            ctx.rect(5, 5, 14, 14)
            ctx.moveTo(5, 10); ctx.lineTo(19, 10)
            ctx.moveTo(5, 15); ctx.lineTo(19, 15)
        } else if (name === "history") {
            ctx.arc(12, 12, 8.5, 0.15 * Math.PI, 1.75 * Math.PI)
            ctx.moveTo(16, 4); ctx.lineTo(20, 4.5); ctx.lineTo(19, 8.5)
            ctx.moveTo(12, 7.5); ctx.lineTo(12, 12); ctx.lineTo(15.5, 14)
        } else if (name === "star") {
            ctx.moveTo(12, 3.5); ctx.lineTo(14.6, 8.8); ctx.lineTo(20.5, 9.7); ctx.lineTo(16.2, 13.8); ctx.lineTo(17.2, 19.6); ctx.lineTo(12, 16.9); ctx.lineTo(6.8, 19.6); ctx.lineTo(7.8, 13.8); ctx.lineTo(3.5, 9.7); ctx.lineTo(9.4, 8.8); ctx.closePath()
        } else if (name === "message") {
            ctx.rect(4, 5, 16, 12)
            ctx.moveTo(8, 17); ctx.lineTo(6, 20); ctx.lineTo(12, 17)
        } else if (name === "move") {
            ctx.moveTo(12, 3); ctx.lineTo(12, 21)
            ctx.moveTo(3, 12); ctx.lineTo(21, 12)
            ctx.moveTo(9, 6); ctx.lineTo(12, 3); ctx.lineTo(15, 6)
            ctx.moveTo(9, 18); ctx.lineTo(12, 21); ctx.lineTo(15, 18)
        } else if (name === "circle-dot") {
            ctx.arc(12, 12, 7.5, 0, Math.PI * 2)
            ctx.moveTo(13.5, 12)
            ctx.arc(12, 12, 2, 0, Math.PI * 2)
        } else if (name === "command") {
            ctx.arc(7, 7, 2.5, 0, Math.PI * 2)
            ctx.moveTo(19.5, 7); ctx.arc(17, 7, 2.5, 0, Math.PI * 2)
            ctx.moveTo(9.5, 17); ctx.arc(7, 17, 2.5, 0, Math.PI * 2)
            ctx.moveTo(19.5, 17); ctx.arc(17, 17, 2.5, 0, Math.PI * 2)
            ctx.rect(9.5, 9.5, 5, 5)
        } else if (name === "qr") {
            ctx.rect(4, 4, 6, 6)
            ctx.rect(14, 4, 6, 6)
            ctx.rect(4, 14, 6, 6)
            ctx.moveTo(14, 14); ctx.lineTo(17, 14); ctx.lineTo(17, 17)
            ctx.moveTo(20, 14); ctx.lineTo(20, 20); ctx.lineTo(14, 20)
        } else if (name === "layers") {
            ctx.moveTo(12, 3); ctx.lineTo(21, 8); ctx.lineTo(12, 13); ctx.lineTo(3, 8); ctx.closePath()
            ctx.moveTo(3, 12.5); ctx.lineTo(12, 17.5); ctx.lineTo(21, 12.5)
            ctx.moveTo(3, 16.5); ctx.lineTo(12, 21.5); ctx.lineTo(21, 16.5)
        } else if (name === "zoom-in") {
            ctx.arc(10.5, 10.5, 6.5, 0, Math.PI * 2)
            ctx.moveTo(15.5, 15.5); ctx.lineTo(20.5, 20.5)
            ctx.moveTo(10.5, 7.5); ctx.lineTo(10.5, 13.5)
            ctx.moveTo(7.5, 10.5); ctx.lineTo(13.5, 10.5)
        } else if (name === "zoom-out") {
            ctx.arc(10.5, 10.5, 6.5, 0, Math.PI * 2)
            ctx.moveTo(15.5, 15.5); ctx.lineTo(20.5, 20.5)
            ctx.moveTo(7.5, 10.5); ctx.lineTo(13.5, 10.5)
        } else if (name === "wine") {
            ctx.moveTo(7, 3); ctx.lineTo(17, 3); ctx.lineTo(16, 10); ctx.quadraticCurveTo(12, 14.5, 8, 10); ctx.closePath()
            ctx.moveTo(12, 13); ctx.lineTo(12, 20)
            ctx.moveTo(8, 20); ctx.lineTo(16, 20)
        } else if (name === "coffee") {
            ctx.rect(4, 8, 12, 9)
            ctx.moveTo(16, 9.5); ctx.quadraticCurveTo(20.5, 9.5, 20.5, 12.5); ctx.quadraticCurveTo(20.5, 15.5, 16, 15.5)
            ctx.moveTo(3, 20); ctx.lineTo(17, 20)
            ctx.moveTo(7, 4); ctx.lineTo(7, 6); ctx.moveTo(11, 4); ctx.lineTo(11, 6)
        } else if (name === "heart") {
            ctx.moveTo(12, 20)
            ctx.quadraticCurveTo(4, 14, 4, 8.5)
            ctx.quadraticCurveTo(4, 5, 7.5, 5)
            ctx.quadraticCurveTo(10.5, 5, 12, 7.8)
            ctx.quadraticCurveTo(13.5, 5, 16.5, 5)
            ctx.quadraticCurveTo(20, 5, 20, 8.5)
            ctx.quadraticCurveTo(20, 14, 12, 20)
        } else if (name === "bell") {
            ctx.moveTo(6, 16); ctx.lineTo(18, 16)
            ctx.moveTo(7, 16); ctx.lineTo(7, 10); ctx.arc(12, 10, 5, Math.PI, 0, false); ctx.lineTo(17, 16)
            ctx.moveTo(10.5, 19); ctx.quadraticCurveTo(12, 20.8, 13.5, 19)
        } else if (name === "help") {
            ctx.arc(12, 12, 9, 0, Math.PI * 2)
            ctx.moveTo(9.4, 9.5)
            ctx.bezierCurveTo(9.4, 7.6, 10.7, 6.7, 12.1, 6.7)
            ctx.bezierCurveTo(13.6, 6.7, 14.7, 7.7, 14.7, 9.1)
            ctx.bezierCurveTo(14.7, 10.6, 12.2, 11.1, 12.1, 13.0)
            ctx.moveTo(12.1, 16.6); ctx.lineTo(12.15, 16.6)
        } else {
            ctx.arc(12, 12, 6, 0, Math.PI * 2)
        }
        ctx.stroke()
    }
}
