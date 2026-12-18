import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

Item {
    id: root
    property var model: null
    property string centerValueText: ""
    property string centerCaptionText: "ФАКТ"
    property int hoveredIndex: -1

    implicitHeight: 165

    readonly property var zoneColors: [
        "#D47946",
        "#6FA36B",
        "#D9A441",
        "#5D8AA8",
        "#9C7197"
    ]

    function colorAt(idx) {
        var n = zoneColors.length
        if (n === 0) return Theme.accent
        var safeIdx = (idx === undefined || idx === null || isNaN(idx)) ? 0 : idx
        return zoneColors[((safeIdx % n) + n) % n]
    }

    readonly property var chartSegments: (root.model && root.model.segments !== undefined) ? root.model.segments : []

    onChartSegmentsChanged: {
        if (hoveredIndex >= chartSegments.length) hoveredIndex = -1
        ringCanvas.requestPaint()
    }
    onHoveredIndexChanged: ringCanvas.requestPaint()

    Connections {
        target: Theme
        function onIsDarkChanged() { ringCanvas.requestPaint() }
    }

    RowLayout {
        anchors.fill: parent
        spacing: Theme.s3

        // Левая часть: настоящая векторная кольцевая диаграмма (Donut) на Canvas
        Item {
            id: ringContainer
            visible: root.width >= 360
            Layout.preferredWidth: Math.min(164, Math.max(122, root.height - 6))
            Layout.preferredHeight: Layout.preferredWidth
            Layout.alignment: Qt.AlignVCenter

            Canvas {
                id: ringCanvas
                anchors.fill: parent
                antialiasing: true
                renderStrategy: Canvas.Cooperative

                onPaint: {
                    var ctx = getContext("2d")
                    ctx.reset()
                    var w = width
                    var h = height
                    var cx = w * 0.5
                    var cy = h * 0.5
                    var outerR = Math.min(w, h) * 0.45
                    var lineW = Math.max(12, outerR * 0.30)
                    var radius = outerR - lineW * 0.5

                    // Базовый фоновый трек кольца
                    ctx.beginPath()
                    ctx.arc(cx, cy, radius, 0, Math.PI * 2, false)
                    ctx.lineWidth = lineW
                    ctx.strokeStyle = Theme.isDark ? "#2D2924" : "#E8E0D5"
                    ctx.stroke()

                    var segs = root.chartSegments
                    if (!segs || segs.length === 0) return

                    var totalShare = 0
                    var activeCount = 0
                    for (var k = 0; k < segs.length; ++k) {
                        var sr = segs[k].shareRatio || 0
                        if (sr > 0.001) {
                            totalShare += sr
                            activeCount++
                        }
                    }
                    if (totalShare <= 0) return

                    var gapAngle = activeCount > 1 ? 0.045 : 0.0
                    var startAngle = -Math.PI * 0.5

                    for (var i = 0; i < segs.length; ++i) {
                        var ratio = (segs[i].shareRatio || 0) / totalShare
                        if (ratio <= 0.001) continue
                        var sweep = ratio * Math.PI * 2
                        var drawStart = startAngle + gapAngle * 0.5
                        var drawEnd = startAngle + sweep - gapAngle * 0.5
                        if (drawEnd <= drawStart) drawEnd = drawStart + 0.02

                        var isHov = (root.hoveredIndex === i)
                        var isDimmed = (root.hoveredIndex >= 0 && !isHov)

                        ctx.save()
                        ctx.beginPath()
                        ctx.arc(cx, cy, isHov ? (radius + 2) : radius, drawStart, drawEnd, false)
                        ctx.lineWidth = isHov ? (lineW + 3) : lineW
                        ctx.lineCap = "round"
                        ctx.globalAlpha = isDimmed ? 0.35 : 1.0
                        ctx.strokeStyle = root.colorAt(i)
                        ctx.stroke()
                        ctx.restore()

                        startAngle += sweep
                    }
                }
            }

            // Центральная подпись внутри кольца: сумма выручки или наведённая зона
            Column {
                anchors.centerIn: parent
                width: parent.width * 0.60
                spacing: 1

                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: {
                        if (root.hoveredIndex >= 0 && root.hoveredIndex < root.chartSegments.length) {
                            return Math.round((root.chartSegments[root.hoveredIndex].shareRatio || 0) * 100) + "%"
                        }
                        return root.centerValueText.length > 0 ? root.centerValueText : "—"
                    }
                    color: root.hoveredIndex >= 0 ? root.colorAt(root.hoveredIndex) : Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: root.hoveredIndex >= 0 ? 18 : 13
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }

                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: {
                        if (root.hoveredIndex >= 0 && root.hoveredIndex < root.chartSegments.length) {
                            return root.chartSegments[root.hoveredIndex].zoneName
                        }
                        return root.centerCaptionText
                    }
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: 9
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
            }
        }

        // Правая часть: компактная интерактивная легенда по зонам (подсвечивает сектор кольца)
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 4

            Repeater {
                model: root.model

                delegate: Rectangle {
                    id: legendRow
                    readonly property bool isRowHovered: root.hoveredIndex === index
                    readonly property color rowAccentColor: root.colorAt(index)
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: Theme.rSm
                    color: isRowHovered ? Theme.surfaceHover : Theme.surfaceRaised
                    border.width: 1
                    border.color: isRowHovered ? rowAccentColor : Qt.alpha(Theme.border, 0.75)
                    clip: true

                    Behavior on color { ColorAnimation { duration: 110 } }
                    Behavior on border.color { ColorAnimation { duration: 110 } }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.s2
                        anchors.rightMargin: Theme.s2
                        spacing: 6

                        Rectangle {
                            width: 9
                            height: 9
                            radius: 4.5
                            color: legendRow.rowAccentColor
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 68
                            text: model.zoneName !== undefined ? model.zoneName : ""
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }

                        Text {
                            Layout.preferredWidth: 32
                            horizontalAlignment: Text.AlignRight
                            text: Math.round((model.shareRatio !== undefined ? model.shareRatio : 0) * 100) + "%"
                            color: legendRow.rowAccentColor
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                            font.weight: Font.Bold
                        }

                        Text {
                            Layout.preferredWidth: 82
                            horizontalAlignment: Text.AlignRight
                            text: model.totalExpectedText !== undefined ? model.totalExpectedText : ""
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                            font.weight: Font.Bold
                            elide: Text.ElideRight
                        }

                        Text {
                            visible: root.width >= 480
                            Layout.preferredWidth: 72
                            horizontalAlignment: Text.AlignRight
                            text: (model.bookingsCount !== undefined ? model.bookingsCount : 0) + " бр. • " + (model.guestsCount !== undefined ? model.guestsCount : 0) + " г."
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            elide: Text.ElideRight
                        }
                    }

                    MouseArea {
                        id: rowMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        onEntered: root.hoveredIndex = index
                        onExited: if (root.hoveredIndex === index) root.hoveredIndex = -1

                        OToolTip {
                            parent: rowMouse
                            visible: rowMouse.containsMouse
                            delay: 200
                            maxWidth: 320
                            text: (model.zoneName || "")
                                  + " • Факт: " + (model.factRevenueText || "—")
                                  + " • Ожидаемая: " + (model.totalExpectedText || "—")
                                  + " (" + (model.bookingsCount || 0) + " бр., " + (model.guestsCount || 0) + " г.)"
                        }
                    }
                }
            }
        }
    }
}
