#ifndef OLKHA_DATA_DATABASE_HPP
#define OLKHA_DATA_DATABASE_HPP

#include "core/domain/Result.hpp"
#include <QDate>
#include <QSqlDatabase>
#include <QString>
#include <QStringList>

namespace Olkha {

class SqlTransaction {
public:
    explicit SqlTransaction(QSqlDatabase& db);
    ~SqlTransaction();

    SqlTransaction(const SqlTransaction&) = delete;
    SqlTransaction& operator=(const SqlTransaction&) = delete;

    bool commit();
    void rollback();

private:
    QSqlDatabase& db_;
    bool active_ = false;
};

// Немедленная пишущая транзакция SQLite (BEGIN IMMEDIATE) для защиты от гонок TOCTOU
class SqlImmediateTransaction {
public:
    explicit SqlImmediateTransaction(QSqlDatabase& db);
    ~SqlImmediateTransaction();

    SqlImmediateTransaction(const SqlImmediateTransaction&) = delete;
    SqlImmediateTransaction& operator=(const SqlImmediateTransaction&) = delete;

    [[nodiscard]] bool isActive() const noexcept { return active_; }
    bool commit();
    void rollback();

private:
    QSqlDatabase& db_;
    bool active_ = false;
};

class Database {
public:
    static constexpr int CURRENT_SCHEMA_VERSION = 3;

    explicit Database(QString connectionName = QStringLiteral("olkha_sql_conn"));
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    [[nodiscard]] StatusResult open(const QString& dbFilePath,
                                    bool seedDemoIfEmpty = true,
                                    const QDate& demoReferenceDate = QDate::currentDate(),
                                    bool autoBackupIfExisting = true);
    void close();

    [[nodiscard]] bool isOpen() const;
    [[nodiscard]] QSqlDatabase& connection() noexcept { return db_; }
    [[nodiscard]] const QSqlDatabase& connection() const noexcept { return db_; }
    [[nodiscard]] int schemaVersion() const;
    [[nodiscard]] const QString& filePath() const noexcept { return dbFilePath_; }

    // Создаёт горячую атомарную резервную копию БД в подпапке backups/ и хранит последние maxBackups файлов
    [[nodiscard]] Result<QString> createBackup(int maxBackups = 7,
                                               const QString& protectedFileName = QString{});
    [[nodiscard]] StatusResult restoreFromBackup(const QString& backupFileName);
    [[nodiscard]] StatusResult resetDemoDataForDate(const QDate& referenceDate = QDate::currentDate());
    [[nodiscard]] QStringList listBackups() const;

    [[nodiscard]] static QString resolveDefaultDatabasePath();
    [[nodiscard]] static bool isDirectoryWritable(const QString& dirPath);
    [[nodiscard]] static QString hashPinWithSalt(const QString& plainPin, const QString& salt);
    [[nodiscard]] static bool verifyPinWithSalt(const QString& plainPin,
                                                const QString& salt,
                                                const QString& storedHash);

    // Доступно для модульного тестирования парсера SQL-скриптов
    [[nodiscard]] StatusResult executeSqlScript(const QString& sqlContent);

private:
    QString connectionName_;
    QString dbFilePath_;
    QSqlDatabase db_;

    [[nodiscard]] StatusResult runMigrations();
    [[nodiscard]] Result<QString> loadSeedSqlForDate(const QDate& referenceDate) const;
    [[nodiscard]] StatusResult runSeedIfEmpty(const QDate& referenceDate);
    void backfillNormalizedGuestPhones();
    void migrateLegacyFloorLayoutIfUntouched();
    void ensureDefaultStaffSeeded();
};

} // namespace Olkha

#endif // OLKHA_DATA_DATABASE_HPP
