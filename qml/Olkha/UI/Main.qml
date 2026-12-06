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

    function toggleFullScreen() {
        if (visibility === Window.FullScreen) {
            showMaximized()
        } else {
            showFullScreen()
        }
    }

    Shortcut {
        sequence: "F11"
        onActivated: mainWindow.toggleFullScreen()
    }

    Shortcut {
        sequence: "Escape"
        enabled: mainWindow.isFullScreen
        onActivated: mainWindow.showMaximized()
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
