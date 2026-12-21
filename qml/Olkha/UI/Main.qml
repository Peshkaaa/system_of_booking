import QtQuick
import QtQuick.Window
import QtQuick.Controls.Basic
import Olkha.UI

ApplicationWindow {
    id: mainWindow
    width: 1280
    height: 760
    minimumWidth: 1000
    minimumHeight: 620
    visible: true
    title: app
        ? (app.restaurantName + " — Система бронирования и управления залом (" + app.restaurantSubtitle + " • " + app.currencyCode + ")")
        : "Ольха — Система бронирования и управления залом ресторана"
    color: Theme.bg

    readonly property bool isFullScreen: visibility === Window.FullScreen
    property bool pendingFullScreen: false

    function completeFullScreenTransition() {
        if (!pendingFullScreen)
            return
        pendingFullScreen = false
        showFullScreen()
        requestActivate()
    }

    function exitFullScreen() {
        var wasPending = pendingFullScreen
        pendingFullScreen = false
        if (visibility === Window.FullScreen || wasPending) {
            showMaximized()
            requestActivate()
        }
    }

    function toggleFullScreen() {
        if (visibility === Window.FullScreen || pendingFullScreen) {
            exitFullScreen()
            return
        }
        if (visibility === Window.Maximized) {
            // Снимаем WS_MAXIMIZE перед переходом в FullScreen, чтобы Windows 11 скрывала панель задач
            pendingFullScreen = true
            showNormal()
            Qt.callLater(mainWindow.completeFullScreenTransition)
        } else {
            showFullScreen()
            requestActivate()
        }
    }

    Shortcut {
        sequence: "F11"
        autoRepeat: false
        onActivated: mainWindow.toggleFullScreen()
    }

    Shortcut {
        sequence: "Escape"
        autoRepeat: false
        enabled: mainWindow.isFullScreen || mainWindow.pendingFullScreen
        onActivated: mainWindow.exitFullScreen()
    }

    AppShell {
        id: appShellItem
        objectName: "appShellRoot"
        anchors.fill: parent
        appController: app
        isFullScreen: mainWindow.isFullScreen
        onToggleFullScreenRequested: mainWindow.toggleFullScreen()
    }
}
