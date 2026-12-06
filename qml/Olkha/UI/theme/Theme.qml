pragma Singleton
import QtQuick

QtObject {
    id: theme

    property bool isDark: true

    // Палитра «Ольха»: глубокий вечерний графит/орех и тёплый дневной лен/фарфор
    property color bg:            isDark ? "#11100E" : "#F3EDE3"
    property color bgSidebar:     isDark ? "#0C0B0A" : "#E9E0D3"
    property color surface:       isDark ? "#1B1916" : "#FFFFFF"
    property color surfaceRaised: isDark ? "#24211D" : "#FAF7F2"
    property color surfaceHover:  isDark ? "#2F2A25" : "#EFE8DC"
    property color surfaceInput:  isDark ? "#151311" : "#F6F2EA"

    property color borderSubtle:  isDark ? "#25221E" : "#EAE2D7"
    property color border:        isDark ? "#2E2A25" : "#E2D9CC"
    property color borderStrong:  isDark ? "#4C443B" : "#C7BAAA"
    property color sheenTop:      isDark ? "#1CFFF6EB" : "#99FFFFFF"
    property color shadowColor:   isDark ? "#80000000" : "#24342A1E"
    property color ambientWarm:   isDark ? "#1FD97E4A" : "#18C06231"
    property color ambientCool:   isDark ? "#144B8AB8" : "#124B8AB8"
    property color vipGold:       isDark ? "#E6B455" : "#B8821D"
    property color vipGoldBg:     isDark ? "#332813" : "#FCF1D8"

    property color textPrimary:   isDark ? "#F5EFE6" : "#211E1A"
    property color textSecondary: isDark ? "#BCB2A5" : "#5B534A"
    property color textMuted:     isDark ? "#857B70" : "#8A8075"

    // Фирменный акцент «Ольховое дерево / Медная терракота»
    property color accent:        isDark ? "#D97E4A" : "#C06231"
    property color accentHover:   isDark ? "#E68E5C" : "#A95224"
    property color accentPressed: isDark ? "#BC6838" : "#8F431B"
    property color accentSubtle:  isDark ? "#362318" : "#F7E4D8"
    readonly property color accentText:    "#FFFDF9"

    // Статусы столов и броней (приглушённые природные тона)
    readonly property color statusFree:     isDark ? "#6FA36B" : "#497D45"
    readonly property color statusFreeBg:   isDark ? "#1E2B1E" : "#E2EFE1"
    readonly property color statusBooked:   isDark ? "#D9A441" : "#B57D1E"
    readonly property color statusBookedBg: isDark ? "#332815" : "#F9EDD6"
    readonly property color statusSeated:   isDark ? "#C95B49" : "#B04534"
    readonly property color statusSeatedBg: isDark ? "#341C18" : "#F9E2DE"
    readonly property color statusMuted:    isDark ? "#6E675E" : "#8C8277"
    readonly property color statusMutedBg:  isDark ? "#272421" : "#EAE4DC"

    // Отступы (сетка 4px)
    readonly property int s1: 4
    readonly property int s2: 8
    readonly property int s3: 12
    readonly property int s4: 16
    readonly property int s5: 20
    readonly property int s6: 24
    readonly property int s8: 32

    // Радиусы скругления
    readonly property int rSm: 6
    readonly property int rMd: 10
    readonly property int rLg: 14
    readonly property int rXl: 18

    // Типографика
    readonly property string fontFamily: "Segoe UI"
    readonly property int fontXs:  11
    readonly property int fontSm:  12
    readonly property int fontMd:  13
    readonly property int fontLg:  15
    readonly property int fontXl:  18
    readonly property int font2xl: 22

    // Точки перелома адаптивной сетки
    readonly property int bpCompact: 1120
    readonly property int bpWide:    1560
}
