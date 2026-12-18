import QtQuick
import QtQuick.Templates as T
import Olkha.UI

T.ToolTip {
    id: control
    property real maxWidth: 300
    property color borderColor: Theme.borderStrong

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             contentHeight + topPadding + bottomPadding)

    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent | T.Popup.CloseOnReleaseOutsideParent
    delay: 300
    timeout: 5000
    margins: 10
    leftPadding: 10
    rightPadding: 10
    topPadding: 7
    bottomPadding: 7

    function reposition() {
        if (!parent) return
        var tipW = Math.max(1, control.implicitWidth)
        var tipH = Math.max(1, control.implicitHeight)
        var ov = T.Overlay.overlay
        if (!ov || ov.width <= 0 || ov.height <= 0) {
            control.x = Math.round((parent.width - tipW) * 0.5)
            control.y = -tipH - 6
            return
        }

        // Вычисляем реальный экранный прямоугольник родителя в координатах Overlay
        // (корректно учитывает scale родителя, например изотропную сцену FloorPlan)
        var tl = parent.mapToItem(ov, 0, 0)
        var br = parent.mapToItem(ov, parent.width, parent.height)
        var pLeft = Math.min(tl.x, br.x)
        var pRight = Math.max(tl.x, br.x)
        var pTop = Math.min(tl.y, br.y)
        var pBottom = Math.max(tl.y, br.y)
        var m = Math.max(4, control.margins)

        var maxAllowedX = Math.max(m, ov.width - tipW - m)
        var targetOvX = Math.max(m, Math.min(maxAllowedX, Math.round((pLeft + pRight - tipW) * 0.5)))

        var aboveY = Math.round(pTop - tipH - 6)
        var belowY = Math.round(pBottom + 6)
        var maxAllowedY = Math.max(m, ov.height - tipH - m)
        var targetOvY = aboveY
        if (aboveY < m) {
            targetOvY = (belowY + tipH <= ov.height - m)
                ? belowY
                : Math.max(m, Math.min(maxAllowedY, belowY))
        } else if (aboveY > maxAllowedY) {
            targetOvY = maxAllowedY
        }

        var localPt = parent.mapFromItem(ov, targetOvX, targetOvY)
        control.x = localPt.x
        control.y = localPt.y
    }

    onAboutToShow: {
        if (!control.text || control.text.trim().length === 0) {
            control.close()
            return
        }
        reposition()
    }
    onImplicitWidthChanged: if (visible) reposition()
    onImplicitHeightChanged: if (visible) reposition()
    onTextChanged: {
        if (visible) {
            if (!control.text || control.text.trim().length === 0) {
                control.close()
            } else {
                reposition()
            }
        }
    }

    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 110; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        NumberAnimation { property: "opacity"; from: 1.0; to: 0.0; duration: 80; easing.type: Easing.InCubic }
    }

    contentItem: Item {
        readonly property real innerMaxWidth: Math.max(40, control.maxWidth - control.leftPadding - control.rightPadding)
        readonly property real desiredWidth: Math.min(Math.ceil(measureText.implicitWidth) + 2, innerMaxWidth)

        implicitWidth: desiredWidth
        implicitHeight: Math.ceil(tipText.implicitHeight)

        Text {
            id: measureText
            visible: false
            text: control.text
            textFormat: Text.PlainText
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontXs
            wrapMode: Text.NoWrap
        }

        Text {
            id: tipText
            width: parent.desiredWidth
            text: control.text
            textFormat: Text.PlainText
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontXs
            wrapMode: Text.Wrap
            lineHeight: 1.25
        }
    }

    background: Rectangle {
        radius: Theme.rMd
        color: Theme.isDark ? Theme.surfaceRaised : Theme.surface
        border.width: 1
        border.color: control.borderColor
    }
}
