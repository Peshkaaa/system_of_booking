#include "app/AppController.hpp"
#include "app/DishImageProvider.hpp"
#include "data/Database.hpp"
#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <iostream>

int main(int argc, char* argv[]) {
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QGuiApplication app(argc, argv);

    QSettings savedThemeSettings(QStringLiteral("OlkhaMinsk"), QStringLiteral("OlkhaBooking"));
    const bool hadSavedTheme = savedThemeSettings.contains(QStringLiteral("ui/darkTheme"));
    const QVariant prevTheme = savedThemeSettings.value(QStringLiteral("ui/darkTheme"));
    struct ThemeRestoreGuard {
        bool had;
        QVariant val;
        ~ThemeRestoreGuard() {
            QSettings s(QStringLiteral("OlkhaMinsk"), QStringLiteral("OlkhaBooking"));
            if (had) s.setValue(QStringLiteral("ui/darkTheme"), val);
            else s.remove(QStringLiteral("ui/darkTheme"));
        }
    } themeGuard{hadSavedTheme, prevTheme};

    QString outDir = QCoreApplication::applicationDirPath() + QStringLiteral("/snapshots");
    if (app.arguments().size() > 1) {
        outDir = app.arguments().at(1);
    }
    QDir().mkpath(outDir);

    QTemporaryDir tempDbDir;
    QDir(tempDbDir.path()).mkpath(QStringLiteral("OlkhaBooking/data"));
    const QString dbPath = tempDbDir.filePath(QStringLiteral("OlkhaBooking/data/olkha.db"));

    Olkha::Database db(QStringLiteral("snapshot_conn"));
    auto res = db.open(dbPath, true, QDate(2026, 10, 29));
    if (!res.isOk()) {
        std::cerr << "DB open error: " << res.error().toStdString() << "\n";
        return 1;
    }
    (void)db.createBackup(7);

    Olkha::AppController controller(db);
    controller.setSelectedDate(QStringLiteral("2026-10-29"));
    controller.dismissToast();

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("dishphoto"), new Olkha::DishImageProvider());
    engine.rootContext()->setContextProperty(QStringLiteral("app"), &controller);
    engine.loadFromModule(QStringLiteral("Olkha.UI"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty()) {
        std::cerr << "Failed to load Main.qml\n";
        return 1;
    }

    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if (!window) return 1;

    auto capture = [&](const QString& fileName, int w, int h) {
        controller.dismissToast();
        window->resize(w, h);
        QCoreApplication::processEvents();
        QTest::qWait(260);
        QCoreApplication::processEvents();

        const QImage img = window->grabWindow();
        const QString fullPath = QDir(outDir).filePath(fileName);
        img.save(fullPath);
        std::cout << "Saved snapshot: " << fullPath.toStdString()
                  << " (" << img.width() << "x" << img.height() << ")\n";
    };

    // 1. Экран PIN-блокировки смены
    controller.setIsDarkTheme(true);
    controller.setSidebarCollapsed(false);
    controller.lockTerminal();
    capture(QStringLiteral("01_pin_lock_screen.png"), 1460, 900);

    // Разблокируем смену Управляющего (PIN 0000)
    (void)controller.loginWithPin(QStringLiteral("0000"));
    controller.dismissToast();

    // 2. Пропорциональный 2D-план зала + активная карточка занятого VIP-стола #9 [V1]
    controller.setCurrentPage(0);
    controller.setFloorViewMode(0);
    controller.setFloorEditMode(false);
    controller.setSelectedTableId(9);
    capture(QStringLiteral("02_floor_2d_dark_wide.png"), 1460, 900);

    // 3. 2D-план зала + карточка свободного стола #2 [W2] с мгновенной посадкой
    controller.setSelectedTableId(2);
    capture(QStringLiteral("03_floor_2d_free_table_inline.png"), 1460, 900);

    // 4. Режим «Шахматка дня» (Gantt-расписание всех 12 столов)
    controller.setFloorViewMode(1);
    capture(QStringLiteral("04_floor_gantt_day_view.png"), 1460, 900);

    // 5. Режим «Конструктор зала» (Drag-and-Drop Управляющего)
    controller.setFloorViewMode(0);
    controller.setFloorEditMode(true);
    capture(QStringLiteral("05_floor_editor_mode.png"), 1460, 900);
    controller.setFloorEditMode(false);

    // 6. Светлая тема («День») на 2D-плане зала
    controller.setIsDarkTheme(false);
    controller.setSelectedTableId(1);
    capture(QStringLiteral("06_floor_2d_light_wide.png"), 1460, 900);
    controller.setIsDarkTheme(true);

    // 7. Запись и Хостес
    controller.setCurrentPage(1);
    capture(QStringLiteral("07_booking_crm_dark_wide.png"), 1460, 900);

    // 8. Умные рекомендации (вкладка 0: столы, вкладка 1: сомелье)
    controller.setCurrentPage(2);
    capture(QStringLiteral("08_recommend_dark_wide.png"), 1460, 900);
    if (auto* recPage = window->findChild<QObject*>(QStringLiteral("recommendPageView"))) {
        recPage->setProperty("activeTab", 1);
        capture(QStringLiteral("08b_recommend_sommelier_dark_wide.png"), 1460, 900);
        recPage->setProperty("activeTab", 0);
    }

    // 9. Авторское меню (витрина в тёмной/светлой темах + поповер «?» + редактор фото блюда)
    controller.addDishByIdToCart(1, 2);
    controller.addDishByIdToCart(5, 1);
    controller.setCurrentPage(3);
    capture(QStringLiteral("09_menu_dark_wide.png"), 1460, 900);
    if (auto* menuPage = window->findChild<QObject*>(QStringLiteral("menuPageView"))) {
        QMetaObject::invokeMethod(menuPage, "openDishInfoById", Q_ARG(QVariant, 1));
        capture(QStringLiteral("09b_menu_dish_info_popup.png"), 1460, 900);
        if (auto* popupObj = window->findChild<QObject*>(QStringLiteral("dishInfoPopup"))) {
            QMetaObject::invokeMethod(popupObj, "close");
        }

        QMetaObject::invokeMethod(menuPage, "openDishEditorById", Q_ARG(QVariant, 5));
        if (auto* editorObj = window->findChild<QObject*>(QStringLiteral("dishEditorDialog"))) {
            editorObj->setProperty("galleryExpanded", true);
        }
        capture(QStringLiteral("09d_menu_dish_editor.png"), 1460, 900);
        if (auto* editorObj = window->findChild<QObject*>(QStringLiteral("dishEditorDialog"))) {
            QMetaObject::invokeMethod(editorObj, "close");
        }
    }
    controller.setIsDarkTheme(false);
    capture(QStringLiteral("09c_menu_light_wide.png"), 1460, 900);
    controller.setIsDarkTheme(true);
    controller.preorderCartModel()->clear();

    // 10. CRM-база гостей и история визитов
    controller.setCurrentPage(4);
    capture(QStringLiteral("10_guests_crm_dark_wide.png"), 1460, 900);

    // 11. Отзывы гостей и Аналитика выручки
    controller.setCurrentPage(5);
    capture(QStringLiteral("11_reviews_analytics_dark_wide.png"), 1460, 900);

    // 12. Настройки ресторана, резервные копии БД и RBAC
    controller.setCurrentPage(6);
    capture(QStringLiteral("12_settings_db_dark_wide.png"), 1460, 900);

    // 12б. Живая лента смены Хостес + Тепловая карта выручки столов на 2D-чертеже
    controller.setCurrentPage(0);
    controller.setFloorViewMode(0);
    controller.setFloorLiveFeedOpen(true);
    controller.setFloorHeatmapMode(true);
    controller.setSelectedTableId(9);
    capture(QStringLiteral("16_floor_live_feed_heatmap.png"), 1460, 900);
    controller.setFloorLiveFeedOpen(false);
    controller.setFloorHeatmapMode(false);

    // 12в. Глобальная командная палитра Ctrl+K и Гостевой QR-пречек
    if (auto* shellObj = window->findChild<QObject*>(QStringLiteral("appShellRoot"))) {
        QMetaObject::invokeMethod(shellObj, "openCommandPalette");
        capture(QStringLiteral("17_command_palette_ctrl_k.png"), 1460, 900);
        QMetaObject::invokeMethod(shellObj, "closeCommandPalette");

        QMetaObject::invokeMethod(shellObj,
                                  "openReceiptPreview",
                                  Q_ARG(int, 1002),
                                  Q_ARG(QString, QStringLiteral("BK-1002")));
        capture(QStringLiteral("18_receipt_qr_modal.png"), 1460, 900);
        QMetaObject::invokeMethod(shellObj, "closeReceiptPreview");
    }

    // 13–15. Проверка адаптивности: 1280x800 (ноутбук 150% DPI) и минимум 1000x620
    controller.setSidebarCollapsed(true);
    controller.setCurrentPage(0);
    controller.setSelectedTableId(2);
    capture(QStringLiteral("13_floor_1280x800_collapsed.png"), 1280, 800);

    controller.setCurrentPage(4);
    capture(QStringLiteral("14_guests_1280x800_collapsed.png"), 1280, 800);

    controller.setCurrentPage(6);
    capture(QStringLiteral("15_settings_1000x620_min.png"), 1000, 620);

    // 19. Ночная смена (12:00..02:00 +1) в Шахматке дня с визитом после полуночи
    controller.setSidebarCollapsed(false);
    (void)controller.saveRestaurantSettings(
        QStringLiteral("Ольха"), QStringLiteral("Ресторан • Минск"), QStringLiteral("BYN"),
        12 * 60, 26 * 60, 5, 45.0);
    controller.setSelectedDate(QStringLiteral("2026-10-29"));
    controller.setSelectedMinutes(24 * 60 + 30); // 00:30 (+1)
    controller.setDurationMinutes(90);
    (void)controller.submitReservation(
        QStringLiteral("online"), QStringLiteral("Анна Ночная"), QStringLiteral("+375297770099"),
        2, 2, QStringLiteral("Свидание"), QStringLiteral("Поздний ужин после 00:00"));
    controller.setCurrentPage(0);
    controller.setFloorViewMode(1);
    capture(QStringLiteral("19_overnight_gantt.png"), 1460, 900);

    return 0;
}
