import QtQuick
import QtQuick.Layouts
import Olkha.UI

Rectangle {
    id: root
    property string status: "confirmed" // "confirmed", "seated", "completed", "cancelled" или "free", "booked"
    property string label: ""

    readonly property color pillFg: {
        if (status === "free") return Theme.statusFree
        if (status === "confirmed" || status === "booked") return Theme.statusBooked
        if (status === "seated") return Theme.statusSeated
        if (status === "completed") return Theme.statusFree
        return Theme.statusMuted
    }

    readonly property color pillBg: {
        if (status === "free") return Theme.statusFreeBg
        if (status === "confirmed" || status === "booked") return Theme.statusBookedBg
        if (status === "seated") return Theme.statusSeatedBg
        if (status === "completed") return Theme.statusFreeBg
        return Theme.statusMutedBg
    }

    implicitWidth: row.implicitWidth + Theme.s4
    implicitHeight: 24
    radius: 12
    color: pillBg
    border.width: 1
    border.color: Qt.alpha(pillFg, 0.45)

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: 6

        Rectangle {
            width: 7
            height: 7
            radius: 3.5
            color: root.pillFg
        }

        Text {
            text: root.label
            color: root.pillFg
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontXs
            font.weight: Font.DemiBold
        }
    }
}
