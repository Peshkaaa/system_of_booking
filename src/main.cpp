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

#ifdef Q_OS_WIN
#include <windows.h>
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
#endif
        window->showMaximized();
    }

    return app.exec();
}
