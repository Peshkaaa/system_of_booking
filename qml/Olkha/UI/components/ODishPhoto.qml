import QtQuick
import QtQuick.Window
import Olkha.UI

Rectangle {
    id: root

    property string photoUrl: ""
    property string category: ""
    property real cornerRadius: Theme.rMd
    property real imageScale: 1.0
    property real imageOffsetY: 0
    property bool hovered: false
    property bool heroBackdrop: false
    property bool showBottomGradient: false
    property string bottomLabel: ""
    property bool showBorder: true
    property bool activeEffect: true
    property real fallbackCenterY: bottomLabel.length > 0 ? 0.39 : 0.50

    readonly property bool hasPhoto: photoImg.status === Image.Ready
    readonly property real dpr: Math.max(1.0, Screen.devicePixelRatio || 1.0)
    readonly property string providerSource: {
        if (!activeEffect || !photoUrl || photoUrl.length === 0 || width <= 0 || height <= 0) {
            return ""
        }
        return "image://dishphoto/render?src=" + encodeURIComponent(photoUrl)
             + "&mode=" + (heroBackdrop ? "hero" : "thumb")
             + "&w=" + Math.round(width)
             + "&h=" + Math.round(height)
             + "&r=" + Math.round(cornerRadius)
             + "&sc=" + imageScale.toFixed(2)
             + "&oy=" + Math.round(imageOffsetY)
             + "&grad=" + ((showBottomGradient || heroBackdrop) ? "1" : "0")
    }

    radius: cornerRadius
    color: hasPhoto ? "transparent" : categoryTintBg(category)

    function categoryTintBg(cat) {
        if (Theme.isDark) {
            if (cat === "Горячее") return "#2B1D17"
            if (cat === "Закуски") return "#1D2822"
            if (cat === "Супы")    return "#2A2418"
            if (cat === "Десерты") return "#2B1E26"
            return "#19252E"
        } else {
            if (cat === "Горячее") return "#F8E5DA"
            if (cat === "Закуски") return "#E2F1E6"
            if (cat === "Супы")    return "#F8EEDB"
            if (cat === "Десерты") return "#F6E3EE"
            return "#E0EEF8"
        }
    }

    function paintFallbackArt(ctx, w, h, cat, dark, cyRatio) {
        ctx.reset()
        var cx = w * 0.5
        var cy = h * cyRatio
        var avail = Math.min(w, h)
        var s = Math.min(1.45, Math.max(0.42, (avail - Math.min(24, avail * 0.25)) / 68.0))
        ctx.save()
        ctx.translate(cx, cy)
        ctx.scale(s, s)
        ctx.translate(-cx, -cy)

        ctx.beginPath()
        ctx.ellipse(cx - 31, cy - 29, 62, 62)
        ctx.fillStyle = dark ? "rgba(0,0,0,0.36)" : "rgba(40,25,15,0.12)"
        ctx.fill()

        ctx.beginPath()
        ctx.ellipse(cx - 30, cy - 30, 60, 60)
        ctx.fillStyle = dark ? "#332E2A" : "#FFFFFF"
        ctx.fill()
        ctx.lineWidth = 1.2
        ctx.strokeStyle = dark ? "rgba(255,245,235,0.16)" : "rgba(60,45,30,0.12)"
        ctx.stroke()

        ctx.beginPath()
        ctx.ellipse(cx - 22, cy - 22, 44, 44)
        ctx.strokeStyle = dark ? "rgba(255,245,235,0.08)" : "rgba(60,45,30,0.07)"
        ctx.lineWidth = 1
        ctx.stroke()

        if (cat === "Горячее") {
            ctx.beginPath()
            ctx.ellipse(cx - 16, cy - 11, 30, 21)
            ctx.fillStyle = "#9C4A2D"
            ctx.fill()
            ctx.strokeStyle = "#692D18"
            ctx.lineWidth = 1.2
            ctx.stroke()

            ctx.strokeStyle = "#4A1E0E"
            ctx.lineWidth = 1.6
            for (var gi = -8; gi <= 8; gi += 5) {
                ctx.beginPath()
                ctx.moveTo(cx + gi - 3, cy - 7)
                ctx.lineTo(cx + gi + 2, cy + 6)
                ctx.stroke()
            }
            ctx.strokeStyle = "#6FB06A"
            ctx.lineWidth = 1.8
            ctx.beginPath()
            ctx.moveTo(cx - 10, cy - 13); ctx.lineTo(cx + 9, cy - 15)
            ctx.stroke()
            ctx.fillStyle = "#D97E4A"
            ctx.beginPath(); ctx.ellipse(cx + 11, cy + 9, 5, 5); ctx.fill()
            ctx.beginPath(); ctx.ellipse(cx + 5, cy + 14, 3.5, 3.5); ctx.fill()
        } else if (cat === "Закуски") {
            ctx.beginPath()
            ctx.ellipse(cx - 14, cy - 14, 28, 28)
            ctx.fillStyle = "#E07A5F"
            ctx.fill()
            ctx.beginPath()
            ctx.ellipse(cx - 8, cy - 8, 16, 16)
            ctx.fillStyle = "#81B29A"
            ctx.fill()
            ctx.beginPath()
            ctx.ellipse(cx - 3, cy - 3, 6, 6)
            ctx.fillStyle = "#F4F1DE"
            ctx.fill()
        } else if (cat === "Супы") {
            ctx.beginPath()
            ctx.ellipse(cx - 18, cy - 18, 36, 36)
            ctx.fillStyle = "#C9965B"
            ctx.fill()
            ctx.strokeStyle = "#FFF5E4"
            ctx.lineWidth = 1.6
            ctx.beginPath()
            ctx.arc(cx, cy, 9, 0, Math.PI * 1.65, false)
            ctx.stroke()
            ctx.fillStyle = "#5E9E62"
            ctx.beginPath(); ctx.ellipse(cx - 3, cy - 3, 6, 6); ctx.fill()
        } else if (cat === "Десерты") {
            ctx.beginPath()
            ctx.moveTo(cx - 14, cy + 10)
            ctx.lineTo(cx + 14, cy + 10)
            ctx.lineTo(cx + 6, cy - 13)
            ctx.closePath()
            ctx.fillStyle = "#D4A373"
            ctx.fill()
            ctx.beginPath()
            ctx.ellipse(cx - 5, cy - 11, 10, 10)
            ctx.fillStyle = "#C94A5A"
            ctx.fill()
            ctx.beginPath()
            ctx.ellipse(cx + 4, cy - 6, 6, 6)
            ctx.fillStyle = "#8CB369"
            ctx.fill()
        } else {
            ctx.beginPath()
            ctx.ellipse(cx - 15, cy - 15, 30, 30)
            ctx.fillStyle = "#4EA8DE"
            ctx.fill()
            ctx.strokeStyle = "#BCE4FA"
            ctx.lineWidth = 1.5
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(cx + 6, cy - 6, 8, 0, Math.PI * 1.2, false)
            ctx.fillStyle = "#F4A261"
            ctx.fill()
            ctx.strokeStyle = "#FFFFFF"
            ctx.lineWidth = 1.2
            ctx.strokeRect(cx - 9, cy - 4, 8, 8)
            ctx.strokeRect(cx - 2, cy + 2, 7, 7)
        }
        ctx.restore()
    }

    // 0-FBO скруглённое изображение от C++ DishImageProvider
    Image {
        id: photoImg
        anchors.fill: parent
        visible: status === Image.Ready
        source: root.providerSource
        sourceSize: Qt.size(
            Math.max(1, Math.round(root.width * root.dpr)),
            Math.max(1, Math.round(root.height * root.dpr)))
        asynchronous: false
        smooth: true
        mipmap: true
        cache: true
    }

    // Ленивый векторный фолбэк (Canvas создаётся ТОЛЬКО если фото отсутствует или недоступно)
    Loader {
        anchors.fill: parent
        active: !root.hasPhoto && root.width > 0 && root.height > 0
        sourceComponent: Canvas {
            id: fallbackCanvas
            antialiasing: true
            renderStrategy: Canvas.Cooperative

            Connections {
                target: Theme
                function onIsDarkChanged() { fallbackCanvas.requestPaint() }
            }

            Connections {
                target: root
                function onCategoryChanged() { fallbackCanvas.requestPaint() }
            }

            onPaint: {
                root.paintFallbackArt(
                    getContext("2d"),
                    width,
                    height,
                    root.category,
                    Theme.isDark,
                    root.fallbackCenterY)
            }
        }
    }

    // Мягкий hover-блик без FBO
    Rectangle {
        anchors.fill: parent
        radius: root.cornerRadius
        color: "#16FFF6EB"
        opacity: root.hovered ? 1.0 : 0.0
        visible: opacity > 0.01

        Behavior on opacity { NumberAnimation { duration: 130 } }
    }

    // Чистая подпись категории поверх нижнего градиента (без коробочного бордера)
    Item {
        visible: root.bottomLabel.length > 0 && root.hasPhoto
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 20

        Text {
            anchors.centerIn: parent
            anchors.verticalCenterOffset: -1
            text: root.bottomLabel
            color: "#F6F0E6"
            font.family: Theme.fontFamily
            font.pixelSize: 8
            font.weight: Font.Bold
            font.letterSpacing: 0.75
        }
    }

    // Компактная пилюля категории для векторного фолбэка (читаема в обеих темах)
    Rectangle {
        visible: root.bottomLabel.length > 0 && !root.hasPhoto
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 4
        height: 17
        radius: 5
        color: Theme.isDark ? Qt.alpha("#12100E", 0.78) : Qt.alpha("#FFFFFF", 0.86)

        Text {
            anchors.centerIn: parent
            text: root.bottomLabel
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: 8
            font.weight: Font.Bold
            font.letterSpacing: 0.6
        }
    }

    // Тонкая рамка поверх скруглённого фото (в светлой теме чуть мягче)
    Rectangle {
        visible: root.showBorder
        anchors.fill: parent
        radius: root.cornerRadius
        color: "transparent"
        border.width: 1
        border.color: root.hovered
                      ? Qt.alpha(Theme.accent, 0.88)
                      : (Theme.isDark ? Theme.borderStrong : Qt.alpha(Theme.borderStrong, 0.75))

        Behavior on border.color { ColorAnimation { duration: 130 } }
    }
}
