#include "app/AppController.hpp"
#include "app/DishImageProvider.hpp"
#include "data/Database.hpp"
#include <QGuiApplication>
#include <QIcon>
#include <QLibrary>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>

#ifdef Q_OS_WIN
#include <windows.h>
#include <shobjidl.h>
namespace {
void syncWindowsDarkTitleBar(QQuickWindow* window, bool isDark) {
    if (!window) return;
    using DwmSetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    static auto fn = reinterpret_cast<DwmSetWindowAttributeFn>(
        QLibrary::resolve(QStringLiteral("dwmapi"), "DwmSetWindowAttribute"));
    if (!fn) return;
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (!hwnd) return;
    const BOOL darkFlag = isDark ? TRUE : FALSE;
    // DWMWA_USE_IMMERSIVE_DARK_MODE = 20 (Windows 10 20H1+ / Windows 11)
    fn(hwnd, 20, &darkFlag, sizeof(darkFlag));
}

void syncWindowsFullscreenTaskbar(QQuickWindow* window, bool isFullScreen) {
    if (!window) return;
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (!hwnd) return;

    if (isFullScreen) {
        if (const HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST)) {
            MONITORINFO mi{};
            mi.cbSize = sizeof(mi);
            if (GetMonitorInfoW(monitor, &mi)) {
                const RECT& rc = mi.rcMonitor;
                SetWindowPos(
                    hwnd,
                    HWND_TOP,
                    rc.left,
                    rc.top,
                    rc.right - rc.left,
                    rc.bottom - rc.top,
                    SWP_FRAMECHANGED | SWP_SHOWWINDOW
                );
            }
        }
        SetForegroundWindow(hwnd);
    }

    void* rawTaskbar = nullptr;
    const HRESULT hr = CoCreateInstance(
        CLSID_TaskbarList,
        nullptr,
        CLSCTX_INPROC_SERVER,
        IID_ITaskbarList2,
        &rawTaskbar
    );
    if (SUCCEEDED(hr) && rawTaskbar) {
        auto* taskbar = static_cast<ITaskbarList2*>(rawTaskbar);
        if (SUCCEEDED(taskbar->HrInit())) {
            taskbar->MarkFullscreenWindow(hwnd, isFullScreen ? TRUE : FALSE);
        }
        taskbar->Release();
    }
}
} // namespace
#endif

int main(int argc, char* argv[]) {
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("OlkhaBooking"));
    app.setOrganizationName(QStringLiteral("OlkhaMinsk"));
    app.setWindowIcon(QIcon(QStringLiteral(":/olkha/icons/olkha.png")));

    Olkha::Database db;
    const QString dbPath = Olkha::Database::resolveDefaultDatabasePath();
    const auto openRes = db.open(dbPath, true, QDate::currentDate());
    if (!openRes.isOk()) {
        qWarning() << openRes.error();
    } else if (!dbPath.isEmpty() && dbPath != QStringLiteral(":memory:") && db.listBackups().isEmpty()) {
        // Первичная резервная копия при самом первом запуске (для существующей БД её уже создал db.open())
        (void)db.createBackup(7);
    }

    Olkha::AppController controller(db);
    // При интерактивном запуске приложения требуем ввод PIN-кода сотрудника
    controller.lockTerminal();

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("dishphoto"), new Olkha::DishImageProvider());
    engine.rootContext()->setContextProperty(QStringLiteral("app"), &controller);
    engine.loadFromModule(QStringLiteral("Olkha.UI"), QStringLiteral("Main"));

    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first())) {
#ifdef Q_OS_WIN
        syncWindowsDarkTitleBar(window, controller.isDarkTheme());
        QObject::connect(&controller, &Olkha::AppController::isDarkThemeChanged, window, [window, &controller]() {
            syncWindowsDarkTitleBar(window, controller.isDarkTheme());
        });
        QObject::connect(window, &QQuickWindow::visibilityChanged, window, [window, &controller](QWindow::Visibility vis) {
            if (vis == QWindow::Hidden) {
                return;
            }
            QTimer::singleShot(0, window, [window, &controller]() {
                if (window->visibility() == QWindow::Hidden) {
                    return;
                }
                const bool isFull = (window->visibility() == QWindow::FullScreen);
                syncWindowsFullscreenTaskbar(window, isFull);
                if (!isFull) {
                    syncWindowsDarkTitleBar(window, controller.isDarkTheme());
                }
            });
        });
        QObject::connect(window, &QQuickWindow::activeChanged, window, [window]() {
            if (!window->isActive() || window->visibility() != QWindow::FullScreen) {
                return;
            }
            QTimer::singleShot(0, window, [window]() {
                if (window->isActive() && window->visibility() == QWindow::FullScreen) {
                    syncWindowsFullscreenTaskbar(window, true);
                }
            });
        });
#endif
        window->showMaximized();
    }

    return app.exec();
}
