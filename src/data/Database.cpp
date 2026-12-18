#include "Database.hpp"
#include "core/domain/Entities.hpp"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageAuthenticationCode>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>
#include <QVariant>
#include <cmath>

static void initOlkhaSqlResources() {
    Q_INIT_RESOURCE(sql_resources);
}

namespace Olkha {

// ============================================================================
// SqlTransaction & SqlImmediateTransaction
// ============================================================================

SqlTransaction::SqlTransaction(QSqlDatabase& db)
    : db_(db)
    , active_(db_.transaction()) {}

SqlTransaction::~SqlTransaction() {
    if (active_) {
        db_.rollback();
    }
}

bool SqlTransaction::commit() {
    if (!active_) return false;
    active_ = false;
    return db_.commit();
}

void SqlTransaction::rollback() {
    if (!active_) return;
    active_ = false;
    db_.rollback();
}

SqlImmediateTransaction::SqlImmediateTransaction(QSqlDatabase& db)
    : db_(db) {
    QSqlQuery q(db_);
    active_ = q.exec(QStringLiteral("BEGIN IMMEDIATE TRANSACTION;"));
}

SqlImmediateTransaction::~SqlImmediateTransaction() {
    if (active_) {
        rollback();
    }
}

bool SqlImmediateTransaction::commit() {
    if (!active_) return false;
    active_ = false;
    QSqlQuery q(db_);
    return q.exec(QStringLiteral("COMMIT;"));
}

void SqlImmediateTransaction::rollback() {
    if (!active_) return;
    active_ = false;
    QSqlQuery q(db_);
    q.exec(QStringLiteral("ROLLBACK;"));
}

// ============================================================================
// Database
// ============================================================================

Database::Database(QString connectionName)
    : connectionName_(std::move(connectionName)) {
    initOlkhaSqlResources();
}

Database::~Database() {
    close();
    db_ = QSqlDatabase();
    if (!connectionName_.isEmpty() && QSqlDatabase::contains(connectionName_)) {
        QSqlDatabase::removeDatabase(connectionName_);
    }
}

bool Database::isDirectoryWritable(const QString& dirPath) {
    QDir dir(dirPath);
    if (!dir.exists()) {
        if (!QDir().mkpath(dirPath)) {
            return false;
        }
    }
    const QString probePath = dir.filePath(
        QString(".olkha_write_probe_%1").arg(QUuid::createUuid().toString(QUuid::Id128).left(8)));
    QFile probe(probePath);
    if (!probe.open(QIODevice::WriteOnly)) {
        return false;
    }
    probe.write("ok", 2);
    probe.close();
    QFile::remove(probePath);
    return true;
}

QString Database::resolveDefaultDatabasePath() {
    const QString appDir = QCoreApplication::applicationDirPath();
    const QString portablePath = appDir + QStringLiteral("/data");
    if (QDir(portablePath).exists() && isDirectoryWritable(portablePath)) {
        return QDir(portablePath).filePath(QStringLiteral("olkha.db"));
    }

    QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (!appData.isEmpty() && isDirectoryWritable(appData)) {
        return QDir(appData).filePath(QStringLiteral("olkha.db"));
    }

    QDir().mkpath(portablePath);
    return QDir(portablePath).filePath(QStringLiteral("olkha.db"));
}

namespace {
constexpr int kPbkdf2Iterations = 100000;
constexpr int kPbkdf2KeyBytes = 32;

bool constantTimeEquals(const QByteArray& a, const QByteArray& b) noexcept {
    if (a.size() != b.size()) return false;
    unsigned char diff = 0;
    for (qsizetype i = 0; i < a.size(); ++i) {
        diff |= static_cast<unsigned char>(a[i]) ^ static_cast<unsigned char>(b[i]);
    }
    return diff == 0;
}

// Стандартная реализация PBKDF2-HMAC-SHA256 (RFC 2898) на базе QtCore без внешних зависимостей
QByteArray derivePbkdf2Sha256(const QByteArray& password,
                              const QByteArray& salt,
                              int iterations,
                              int keyBytes) {
    QByteArray out;
    out.reserve(keyBytes);
    QMessageAuthenticationCode mac(QCryptographicHash::Sha256, password);
    quint32 blockIndex = 1;

    while (out.size() < keyBytes) {
        QByteArray blockInput = salt;
        char beIdx[4] = {
            static_cast<char>((blockIndex >> 24) & 0xFF),
            static_cast<char>((blockIndex >> 16) & 0xFF),
            static_cast<char>((blockIndex >> 8) & 0xFF),
            static_cast<char>(blockIndex & 0xFF)
        };
        blockInput.append(beIdx, 4);

        mac.reset();
        mac.addData(blockInput);
        QByteArray u = mac.result();
        QByteArray t = u;

        for (int iter = 1; iter < iterations; ++iter) {
            mac.reset();
            mac.addData(u);
            u = mac.result();
            for (qsizetype j = 0; j < t.size(); ++j) {
                t[j] = static_cast<char>(t[j] ^ u[j]);
            }
        }
        out.append(t);
        ++blockIndex;
    }
    out.truncate(keyBytes);
    return out;
}
} // namespace

QString Database::hashPinWithSalt(const QString& plainPin, const QString& salt) {
    const QByteArray derived = derivePbkdf2Sha256(
        plainPin.trimmed().toUtf8(),
        salt.toUtf8(),
        kPbkdf2Iterations,
        kPbkdf2KeyBytes);
    return QStringLiteral("pbkdf2$%1$%2")
        .arg(kPbkdf2Iterations)
        .arg(QString::fromLatin1(derived.toHex()));
}

bool Database::verifyPinWithSalt(const QString& plainPin,
                                 const QString& salt,
                                 const QString& storedHash) {
    const QString cleanPin = plainPin.trimmed();
    if (cleanPin.isEmpty() || storedHash.isEmpty()) return false;

    if (storedHash.startsWith(QLatin1String("pbkdf2$"))) {
        const QStringList parts = storedHash.split(QLatin1Char('$'));
        if (parts.size() != 3) return false;
        bool okIter = false;
        const int iters = parts[1].toInt(&okIter);
        if (!okIter || iters < 1000 || iters > 2000000) return false;
        const QByteArray expected = QByteArray::fromHex(parts[2].toLatin1());
        if (expected.isEmpty()) return false;
        const QByteArray actual = derivePbkdf2Sha256(
            cleanPin.toUtf8(),
            salt.toUtf8(),
            iters,
            static_cast<int>(expected.size()));
        return constantTimeEquals(actual, expected);
    }

    // Обратная совместимость с ранее сохранёнными солёными SHA-256 хэшами
    const QByteArray payload = (salt + QLatin1Char(':') + cleanPin).toUtf8();
    const QByteArray legacyHex = QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex();
    return constantTimeEquals(legacyHex, storedHash.toLatin1());
}

StatusResult Database::open(const QString& dbFilePath,
                            bool seedDemoIfEmpty,
                            const QDate& demoReferenceDate,
                            bool autoBackupIfExisting) {
    dbFilePath_ = dbFilePath;
    bool existedNonEmpty = false;

    if (dbFilePath != QStringLiteral(":memory:")) {
        const QFileInfo fi(dbFilePath);
        existedNonEmpty = fi.exists() && fi.size() > 0;
        if (!fi.dir().exists()) {
            QDir().mkpath(fi.dir().absolutePath());
        }
    }

    if (QSqlDatabase::contains(connectionName_)) {
        db_ = QSqlDatabase::database(connectionName_);
        if (db_.isOpen()) db_.close();
    } else {
        db_ = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName_);
    }

    db_.setDatabaseName(dbFilePath);
    if (!db_.open()) {
        return StatusResult::err(
            QString("Не удалось открыть базу данных SQLite (%1): %2")
                .arg(dbFilePath, db_.lastError().text()));
    }

    {
        QSqlQuery pragma(db_);
        pragma.exec(QStringLiteral("PRAGMA busy_timeout = 3000;"));
        if (dbFilePath != QStringLiteral(":memory:")) {
            pragma.exec(QStringLiteral("PRAGMA journal_mode = WAL;"));
        }
        pragma.exec(QStringLiteral("PRAGMA synchronous = NORMAL;"));
        pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON;"));
    }

    // Автоматический ротируемый бэкап существующей файловой БД при запуске (до миграций)
    if (existedNonEmpty && autoBackupIfExisting) {
        (void)createBackup(7);
    }

    auto migResult = runMigrations();
    if (!migResult.isOk()) {
        return migResult;
    }

    if (seedDemoIfEmpty) {
        auto seedResult = runSeedIfEmpty(demoReferenceDate.isValid() ? demoReferenceDate : QDate::currentDate());
        if (!seedResult.isOk()) {
            return seedResult;
        }
    }

    backfillNormalizedGuestPhones();
    migrateLegacyFloorLayoutIfUntouched();
    ensureDefaultStaffSeeded();

    return StatusResult::ok();
}

void Database::close() {
    if (db_.isOpen()) {
        db_.close();
    }
}

bool Database::isOpen() const {
    return db_.isOpen();
}

int Database::schemaVersion() const {
    QSqlQuery q(db_);
    if (q.exec(QStringLiteral("PRAGMA user_version;")) && q.next()) {
        return q.value(0).toInt();
    }
    return 0;
}

Result<QString> Database::createBackup(int maxBackups, const QString& protectedFileName) {
    if (!db_.isOpen() || dbFilePath_.isEmpty() || dbFilePath_ == QStringLiteral(":memory:")) {
        return Result<QString>::err(QStringLiteral("Резервное копирование доступно только для файловой БД."));
    }

    const QFileInfo dbFi(dbFilePath_);
    const QString backupDirPath = dbFi.dir().filePath(QStringLiteral("backups"));
    if (!QDir().mkpath(backupDirPath)) {
        return Result<QString>::err(QStringLiteral("Не удалось создать каталог backups/."));
    }

    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss_zzz"));
    QString targetPath = QDir(backupDirPath).filePath(
        QString("olkha_backup_%1.db").arg(stamp));
    for (int seq = 1; QFile::exists(targetPath) && seq < 1000; ++seq) {
        targetPath = QDir(backupDirPath).filePath(
            QString("olkha_backup_%1_%2.db").arg(stamp).arg(seq));
    }

    QString escapedPath = QDir::fromNativeSeparators(targetPath);
    escapedPath.replace(QLatin1Char('\''), QStringLiteral("''"));

    QSqlQuery vacuumQ(db_);
    if (!vacuumQ.exec(QString("VACUUM INTO '%1';").arg(escapedPath))) {
        QFile::remove(targetPath);
        {
            QSqlQuery ckpt(db_);
            ckpt.exec(QStringLiteral("PRAGMA wal_checkpoint(FULL);"));
        }
        if (!QFile::copy(dbFilePath_, targetPath)) {
            return Result<QString>::err(
                QString("Не удалось создать резервную копию БД: %1").arg(vacuumQ.lastError().text()));
        }
    }

    // Ротация: оставляем только последние maxBackups копий (не удаляя защищённый файл при восстановлении)
    if (maxBackups > 0) {
        QDir bDir(backupDirPath);
        const QFileInfoList files = bDir.entryInfoList(
            {QStringLiteral("olkha_backup_*.db")},
            QDir::Files,
            QDir::Name | QDir::Reversed); // новые по имени первыми
        for (int i = maxBackups; i < files.size(); ++i) {
            if (!protectedFileName.isEmpty() && files[i].fileName() == protectedFileName) {
                continue;
            }
            QFile::remove(files[i].absoluteFilePath());
        }
    }

    return Result<QString>::ok(targetPath);
}

StatusResult Database::restoreFromBackup(const QString& backupFileName) {
    if (!db_.isOpen() || dbFilePath_.isEmpty() || dbFilePath_ == QStringLiteral(":memory:")) {
        return StatusResult::err(QStringLiteral("Восстановление из копии доступно только для файловой БД."));
    }

    const QString cleanName = backupFileName.trimmed();
    if (cleanName.isEmpty() ||
        cleanName.contains(QLatin1Char('/')) ||
        cleanName.contains(QLatin1Char('\\')) ||
        cleanName.contains(QStringLiteral("..")) ||
        !cleanName.startsWith(QStringLiteral("olkha_backup_")) ||
        !cleanName.endsWith(QStringLiteral(".db"))) {
        return StatusResult::err(QStringLiteral("Некорректное имя файла резервной копии."));
    }

    const QFileInfo dbFi(dbFilePath_);
    const QString backupDirPath = dbFi.dir().filePath(QStringLiteral("backups"));
    const QString sourcePath = QDir(backupDirPath).filePath(cleanName);
    if (!QFileInfo::exists(sourcePath)) {
        return StatusResult::err(QString("Файл резервной копии не найден: %1").arg(cleanName));
    }

    // Предварительная проверка целостности файла копии до закрытия рабочей БД
    {
        const QString probeConnName = QStringLiteral("olkha_restore_probe_") +
            QUuid::createUuid().toString(QUuid::Id128).left(12);
        bool validBackup = false;
        {
            QSqlDatabase probeDb = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), probeConnName);
            probeDb.setDatabaseName(sourcePath);
            probeDb.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
            if (probeDb.open()) {
                QSqlQuery iq(probeDb);
                if (iq.exec(QStringLiteral("PRAGMA integrity_check;")) && iq.next() &&
                    iq.value(0).toString().compare(QLatin1String("ok"), Qt::CaseInsensitive) == 0) {
                    QSqlQuery tq(probeDb);
                    if (tq.exec(QStringLiteral(
                            "SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' "
                            "AND name IN ('settings', 'dining_tables', 'reservations', 'staff_users');")) &&
                        tq.next() && tq.value(0).toInt() == 4) {
                        validBackup = true;
                    }
                }
                probeDb.close();
            }
        }
        QSqlDatabase::removeDatabase(probeConnName);
        if (!validBackup) {
            return StatusResult::err(QStringLiteral("Файл резервной копии повреждён или не является базой данных «Ольха»."));
        }
    }

    // Создаём страховочную копию текущего состояния перед откатом (защищая восстанавливаемый файл от ротации)
    (void)createBackup(10, cleanName);

    // Аккуратно сбрасываем WAL и закрываем соединение перед подменой файла
    {
        QSqlQuery ckpt(db_);
        ckpt.exec(QStringLiteral("PRAGMA wal_checkpoint(TRUNCATE);"));
    }
    db_.close();

    QFile::remove(dbFilePath_ + QStringLiteral("-wal"));
    QFile::remove(dbFilePath_ + QStringLiteral("-shm"));

    const QString tempRestore = dbFilePath_ + QStringLiteral(".restoring");
    QFile::remove(tempRestore);
    if (!QFile::copy(sourcePath, tempRestore)) {
        (void)open(dbFilePath_, false, QDate::currentDate(), false);
        return StatusResult::err(QStringLiteral("Не удалось прочитать файл резервной копии."));
    }

    const QString prevBackup = dbFilePath_ + QStringLiteral(".prev_tmp");
    QFile::remove(prevBackup);
    if (QFile::exists(dbFilePath_) && !QFile::rename(dbFilePath_, prevBackup)) {
        QFile::remove(tempRestore);
        (void)open(dbFilePath_, false, QDate::currentDate(), false);
        return StatusResult::err(QStringLiteral("Файл БД занят другим процессом. Закройте сторонние программы и повторите попытку."));
    }

    if (!QFile::rename(tempRestore, dbFilePath_)) {
        if (QFile::exists(prevBackup)) {
            QFile::rename(prevBackup, dbFilePath_);
        }
        (void)open(dbFilePath_, false, QDate::currentDate(), false);
        return StatusResult::err(QStringLiteral("Не удалось заменить файл базы данных."));
    }

    const auto reopenRes = open(dbFilePath_, false, QDate::currentDate(), false);
    if (!reopenRes.isOk()) {
        db_.close();
        QFile::remove(dbFilePath_);
        if (QFile::exists(prevBackup)) {
            QFile::rename(prevBackup, dbFilePath_);
        }
        (void)open(dbFilePath_, false, QDate::currentDate(), false);
        return reopenRes;
    }

    QFile::remove(prevBackup);
    return StatusResult::ok();
}

Result<QString> Database::loadSeedSqlForDate(const QDate& referenceDate) const {
    const QDate targetDate = referenceDate.isValid() ? referenceDate : QDate::currentDate();
    QFile seedFile(QStringLiteral(":/olkha/sql/seed_demo.sql"));
    if (!seedFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return Result<QString>::err(QStringLiteral("Не найден ресурс демо-данных :/olkha/sql/seed_demo.sql"));
    }

    QString sql = QString::fromUtf8(seedFile.readAll());
    sql.replace(QStringLiteral("{{TODAY}}"),       targetDate.toString("yyyy-MM-dd"));
    sql.replace(QStringLiteral("{{DAY_MINUS_1}}"), targetDate.addDays(-1).toString("yyyy-MM-dd"));
    sql.replace(QStringLiteral("{{DAY_MINUS_2}}"), targetDate.addDays(-2).toString("yyyy-MM-dd"));
    sql.replace(QStringLiteral("{{DAY_MINUS_3}}"), targetDate.addDays(-3).toString("yyyy-MM-dd"));
    sql.replace(QStringLiteral("{{DAY_MINUS_4}}"), targetDate.addDays(-4).toString("yyyy-MM-dd"));
    return Result<QString>::ok(std::move(sql));
}

StatusResult Database::resetDemoDataForDate(const QDate& referenceDate) {
    if (!db_.isOpen()) {
        return StatusResult::err(QStringLiteral("База данных не открыта."));
    }

    const auto seedSqlRes = loadSeedSqlForDate(referenceDate);
    if (!seedSqlRes.isOk()) {
        return StatusResult::err(seedSqlRes.error());
    }

    // Для файловой БД сначала обязательно создаём страховочную резервную копию (храним до 10 копий)
    if (!dbFilePath_.isEmpty() && dbFilePath_ != QStringLiteral(":memory:")) {
        const auto backupRes = createBackup(10);
        if (!backupRes.isOk()) {
            return StatusResult::err(
                QString("Не удалось создать страховочный бэкап перед сбросом: %1").arg(backupRes.error()));
        }
    }

    SqlImmediateTransaction tx(db_);
    if (!tx.isActive()) {
        return StatusResult::err(QStringLiteral("База данных временно занята другой операцией."));
    }

    // Очищаем пользовательские таблицы в строгом порядке внешних ключей (staff_users и audit_log сохраняем!)
    static const QStringList clearStatements = {
        QStringLiteral("DELETE FROM reservation_items;"),
        QStringLiteral("DELETE FROM reservations;"),
        QStringLiteral("DELETE FROM reviews;"),
        QStringLiteral("DELETE FROM waitlist;"),
        QStringLiteral("DELETE FROM dish_tags;"),
        QStringLiteral("DELETE FROM dishes;"),
        QStringLiteral("DELETE FROM dish_categories;"),
        QStringLiteral("DELETE FROM tags;"),
        QStringLiteral("DELETE FROM dining_tables;"),
        QStringLiteral("DELETE FROM zones;"),
        QStringLiteral("DELETE FROM guests;"),
        QStringLiteral("DELETE FROM occasions;"),
        QStringLiteral("DELETE FROM settings;")
    };

    for (const QString& stmt : clearStatements) {
        QSqlQuery delQ(db_);
        if (!delQ.exec(stmt)) {
            return StatusResult::err(QString("Ошибка очистки таблицы: %1").arg(delQ.lastError().text()));
        }
    }

    // Сбрасываем счётчики AUTOINCREMENT только для очищенных таблиц (если sqlite_sequence существует)
    {
        QSqlQuery seqCheck(db_);
        if (seqCheck.exec(QStringLiteral("SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = 'sqlite_sequence';")) &&
            seqCheck.next()) {
            QSqlQuery seqDel(db_);
            if (!seqDel.exec(QStringLiteral(
                    "DELETE FROM sqlite_sequence WHERE name IN "
                    "('reservations', 'reviews', 'waitlist', 'dishes', 'tags', 'guests', 'occasions');"))) {
                return StatusResult::err(seqDel.lastError().text());
            }
        }
    }

    const auto execRes = executeSqlScript(seedSqlRes.value());
    if (!execRes.isOk()) {
        return execRes;
    }

    if (!tx.commit()) {
        return StatusResult::err(db_.lastError().text());
    }

    backfillNormalizedGuestPhones();
    migrateLegacyFloorLayoutIfUntouched();
    ensureDefaultStaffSeeded();
    return StatusResult::ok();
}

QStringList Database::listBackups() const {
    QStringList out;
    if (dbFilePath_.isEmpty() || dbFilePath_ == QStringLiteral(":memory:")) {
        return out;
    }
    const QDir bDir(QFileInfo(dbFilePath_).dir().filePath(QStringLiteral("backups")));
    if (!bDir.exists()) return out;

    const QFileInfoList files = bDir.entryInfoList(
        {QStringLiteral("olkha_backup_*.db")},
        QDir::Files,
        QDir::Name | QDir::Reversed);
    for (const auto& fi : files) {
        const double kb = static_cast<double>(fi.size()) / 1024.0;
        out.push_back(QString("%1 (%2 КБ)").arg(fi.fileName()).arg(kb, 0, 'f', 1));
    }
    return out;
}

StatusResult Database::runMigrations() {
    int currentVersion = schemaVersion();

    if (currentVersion < 1) {
        QFile schemaFile(QStringLiteral(":/olkha/sql/001_schema.sql"));
        if (!schemaFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            return StatusResult::err(QStringLiteral("Не найден ресурс миграции :/olkha/sql/001_schema.sql"));
        }
        const QString sql = QString::fromUtf8(schemaFile.readAll());

        SqlTransaction tx(db_);
        auto execRes = executeSqlScript(sql);
        if (!execRes.isOk()) {
            return execRes;
        }

        QSqlQuery verQuery(db_);
        if (!verQuery.exec(QStringLiteral("PRAGMA user_version = 1;"))) {
            return StatusResult::err(verQuery.lastError().text());
        }
        if (!tx.commit()) {
            return StatusResult::err(db_.lastError().text());
        }
        currentVersion = 1;
    }

    if (currentVersion < 2) {
        QFile mig2File(QStringLiteral(":/olkha/sql/002_v2_features.sql"));
        if (!mig2File.open(QIODevice::ReadOnly | QIODevice::Text)) {
            return StatusResult::err(QStringLiteral("Не найден ресурс миграции :/olkha/sql/002_v2_features.sql"));
        }
        const QString sql2 = QString::fromUtf8(mig2File.readAll());

        // По официальной спецификации SQLite отключаем foreign_keys вне транзакции при пересборке таблиц
        {
            QSqlQuery fkOff(db_);
            fkOff.exec(QStringLiteral("PRAGMA foreign_keys = OFF;"));
        }

        SqlTransaction tx(db_);
        auto execRes = executeSqlScript(sql2);
        if (!execRes.isOk()) {
            tx.rollback();
            QSqlQuery fkOn(db_);
            fkOn.exec(QStringLiteral("PRAGMA foreign_keys = ON;"));
            return execRes;
        }

        QSqlQuery verQuery(db_);
        if (!verQuery.exec(QStringLiteral("PRAGMA user_version = 2;"))) {
            tx.rollback();
            QSqlQuery fkOn(db_);
            fkOn.exec(QStringLiteral("PRAGMA foreign_keys = ON;"));
            return StatusResult::err(verQuery.lastError().text());
        }

        if (!tx.commit()) {
            QSqlQuery fkOn(db_);
            fkOn.exec(QStringLiteral("PRAGMA foreign_keys = ON;"));
            return StatusResult::err(db_.lastError().text());
        }

        {
            QSqlQuery fkOn(db_);
            fkOn.exec(QStringLiteral("PRAGMA foreign_keys = ON;"));
            QSqlQuery fkCheck(db_);
            if (fkCheck.exec(QStringLiteral("PRAGMA foreign_key_check;")) && fkCheck.next()) {
                return StatusResult::err(QStringLiteral("Нарушена целостность внешних ключей после миграции v2."));
            }
        }
        currentVersion = 2;
    }

    if (currentVersion < 3) {
        bool hasImagePathCol = false;
        {
            QSqlQuery ti(db_);
            if (ti.exec(QStringLiteral("PRAGMA table_info(dishes);"))) {
                while (ti.next()) {
                    if (ti.value(1).toString() == QLatin1String("image_path")) {
                        hasImagePathCol = true;
                        break;
                    }
                }
            }
        }

        SqlTransaction tx(db_);
        if (!hasImagePathCol) {
            QFile mig3File(QStringLiteral(":/olkha/sql/003_dish_photos.sql"));
            if (!mig3File.open(QIODevice::ReadOnly | QIODevice::Text)) {
                return StatusResult::err(QStringLiteral("Не найден ресурс миграции :/olkha/sql/003_dish_photos.sql"));
            }
            auto execRes = executeSqlScript(QString::fromUtf8(mig3File.readAll()));
            if (!execRes.isOk()) {
                return execRes;
            }
        }

        QSqlQuery verQuery(db_);
        if (!verQuery.exec(QStringLiteral("PRAGMA user_version = 3;"))) {
            return StatusResult::err(verQuery.lastError().text());
        }
        if (!tx.commit()) {
            return StatusResult::err(db_.lastError().text());
        }
        currentVersion = 3;
    }

    return StatusResult::ok();
}

StatusResult Database::runSeedIfEmpty(const QDate& referenceDate) {
    QSqlQuery countQuery(db_);
    if (!countQuery.exec(QStringLiteral("SELECT COUNT(*) FROM dining_tables;")) || !countQuery.next()) {
        return StatusResult::err(countQuery.lastError().text());
    }
    if (countQuery.value(0).toInt() > 0) {
        return StatusResult::ok();
    }

    const auto seedSqlRes = loadSeedSqlForDate(referenceDate);
    if (!seedSqlRes.isOk()) {
        return StatusResult::err(seedSqlRes.error());
    }

    SqlTransaction tx(db_);
    auto execRes = executeSqlScript(seedSqlRes.value());
    if (!execRes.isOk()) {
        return execRes;
    }
    if (!tx.commit()) {
        return StatusResult::err(db_.lastError().text());
    }
    return StatusResult::ok();
}

void Database::backfillNormalizedGuestPhones() {
    QSqlQuery sel(db_);
    if (!sel.exec(QStringLiteral("SELECT id, phone, phone_norm FROM guests;"))) {
        return;
    }
    struct Pending {
        int id;
        QString norm;
    };
    std::vector<Pending> updates;
    while (sel.next()) {
        const int id = sel.value(0).toInt();
        const QString rawPhone = sel.value(1).toString();
        const QString curNorm = sel.value(2).toString();
        const QString computed = PhoneUtils::normalizePhone(rawPhone);
        if (!computed.isEmpty() && curNorm != computed) {
            updates.push_back(Pending{id, computed});
        }
    }
    if (!updates.empty()) {
        SqlTransaction tx(db_);
        for (const auto& u : updates) {
            QSqlQuery upd(db_);
            upd.prepare(QStringLiteral("UPDATE guests SET phone_norm = ? WHERE id = ?"));
            upd.addBindValue(u.norm);
            upd.addBindValue(u.id);
            upd.exec();
        }
        tx.commit();
    }
}

void Database::migrateLegacyFloorLayoutIfUntouched() {
    // Безопасное неразрушающее обновление координат 12 базовых столов в уже существующих БД v3,
    // если пользователь ещё не менял расстановку в Конструкторе (совпадают со старым шаблоном).
    struct TableCoords {
        double x = 0.0;
        double y = 0.0;
        bool found = false;
    };
    auto loadCoords = [&](int id) {
        TableCoords c;
        QSqlQuery q(db_);
        q.prepare(QStringLiteral("SELECT plan_x, plan_y FROM dining_tables WHERE id = ? LIMIT 1"));
        q.addBindValue(id);
        if (q.exec() && q.next()) {
            c.x = q.value(0).toDouble();
            c.y = q.value(1).toDouble();
            c.found = true;
        }
        return c;
    };
    auto near = [](const TableCoords& c, double ex, double ey) {
        return c.found && std::abs(c.x - ex) < 0.005 && std::abs(c.y - ey) < 0.005;
    };

    const TableCoords m1 = loadCoords(5);
    const TableCoords v1 = loadCoords(9);
    const TableCoords m4 = loadCoords(11);
    const TableCoords b2 = loadCoords(12);

    const bool matchesLegacyPrePolish =
        near(m1, 0.14, 0.52) && near(v1, 0.14, 0.84) && near(m4, 0.62, 0.84) && near(b2, 0.87, 0.84);
    const bool matchesIntermediatePolish =
        near(m1, 0.361, 0.506) && near(v1, 0.129, 0.809) && near(m4, 0.118, 0.506) && near(b2, 0.846, 0.703);

    if (!matchesLegacyPrePolish && !matchesIntermediatePolish) {
        return;
    }

    struct LayoutSpec {
        int id;
        double px;
        double py;
        double wr;
        double hr;
    };
    static constexpr LayoutSpec kSpecs[] = {
        {1,  0.136, 0.191, 0.132, 0.211},
        {2,  0.354, 0.191, 0.132, 0.211},
        {3,  0.613, 0.191, 0.171, 0.183},
        {4,  0.846, 0.191, 0.202, 0.191},
        {5,  0.365, 0.506, 0.171, 0.183},
        {6,  0.616, 0.503, 0.138, 0.220},
        {7,  0.637, 0.811, 0.186, 0.189},
        {8,  0.854, 0.480, 0.141, 0.163},
        {9,  0.138, 0.809, 0.180, 0.186},
        {10, 0.394, 0.820, 0.213, 0.194},
        {11, 0.112, 0.506, 0.166, 0.183},
        {12, 0.854, 0.703, 0.141, 0.163}
    };

    SqlTransaction tx(db_);
    for (const auto& s : kSpecs) {
        QSqlQuery upd(db_);
        upd.prepare(QStringLiteral(
            "UPDATE dining_tables SET plan_x = ?, plan_y = ?, width_ratio = ?, height_ratio = ? WHERE id = ?"));
        upd.addBindValue(s.px);
        upd.addBindValue(s.py);
        upd.addBindValue(s.wr);
        upd.addBindValue(s.hr);
        upd.addBindValue(s.id);
        upd.exec();
    }

    if (matchesLegacyPrePolish) {
        struct DescUpgrade {
            int id;
            const char* oldDesc;
            const char* newDesc;
        };
        static constexpr DescUpgrade kDescUpgrades[] = {
            {9,  "Приватная ложа в VIP-зале у живого дровяного камина со звукоизоляцией",
                 "Приватная ложа VIP-1 у живого дровяного камина со звукоизоляцией"},
            {10, "Большой банкетный стол из белорусского дуба для переговоров и торжеств",
                 "Изолированная банкетная ложа VIP-2 из белорусского дуба (объединяется с VIP-1)"},
            {11, "Тихий семейный уголок с мягкими креслами вдали от входной группы",
                 "Тихий семейный уголок в уединённой нише вдали от входной группы"},
            {12, "Камерный коктейльный столик рядом с открытой кухней и сомелье",
                 "Камерный коктейльный столик у бара рядом с входной лаунж-зоной и сомелье"}
        };
        for (const auto& d : kDescUpgrades) {
            QSqlQuery du(db_);
            du.prepare(QStringLiteral("UPDATE dining_tables SET description = ? WHERE id = ? AND description = ?"));
            du.addBindValue(QString::fromUtf8(d.newDesc));
            du.addBindValue(d.id);
            du.addBindValue(QString::fromUtf8(d.oldDesc));
            du.exec();
        }
    }
    tx.commit();
}

void Database::ensureDefaultStaffSeeded() {
    QSqlQuery cnt(db_);
    if (!cnt.exec(QStringLiteral("SELECT COUNT(*) FROM staff_users;")) || !cnt.next()) {
        return;
    }
    if (cnt.value(0).toInt() > 0) {
        return;
    }

    struct DefaultStaff {
        QString name;
        QString role;
        QString salt;
        QString pin;
    };
    const std::vector<DefaultStaff> defaults = {
        {QStringLiteral("Максим В."), QStringLiteral("manager"), QStringLiteral("olkha_mgr_v2"), QStringLiteral("0000")},
        {QStringLiteral("Анна К."),   QStringLiteral("hostess"), QStringLiteral("olkha_hst_v2"), QStringLiteral("1111")}
    };

    SqlTransaction tx(db_);
    for (const auto& st : defaults) {
        QSqlQuery ins(db_);
        ins.prepare(QStringLiteral(
            "INSERT INTO staff_users (name, role, pin_salt, pin_hash, is_active) VALUES (?, ?, ?, ?, 1)"));
        ins.addBindValue(st.name);
        ins.addBindValue(st.role);
        ins.addBindValue(st.salt);
        ins.addBindValue(hashPinWithSalt(st.pin, st.salt));
        ins.exec();
    }
    tx.commit();
}

StatusResult Database::executeSqlScript(const QString& sqlContent) {
    // Разбиваем скрипт по ';' вне строковых литералов ('...'),
    // однострочных комментариев (-- ...\n) и блочных комментариев (/* ... */)
    QString currentStmt;
    bool inString = false;
    bool inLineComment = false;
    bool inBlockComment = false;

    const qsizetype n = sqlContent.size();
    for (qsizetype i = 0; i < n; ++i) {
        const QChar ch = sqlContent[i];
        const QChar next = (i + 1 < n) ? sqlContent[i + 1] : QChar();

        if (inLineComment) {
            if (ch == QLatin1Char('\n')) {
                inLineComment = false;
                currentStmt.append(ch);
            }
            continue;
        }

        if (inBlockComment) {
            if (ch == QLatin1Char('*') && next == QLatin1Char('/')) {
                inBlockComment = false;
                ++i;
            }
            continue;
        }

        if (!inString) {
            if (ch == QLatin1Char('-') && next == QLatin1Char('-')) {
                inLineComment = true;
                ++i;
                continue;
            }
            if (ch == QLatin1Char('/') && next == QLatin1Char('*')) {
                inBlockComment = true;
                ++i;
                continue;
            }
        }

        if (ch == QLatin1Char('\'')) {
            if (inString && next == QLatin1Char('\'')) {
                currentStmt.append(ch);
                currentStmt.append(next);
                ++i;
                continue;
            }
            inString = !inString;
            currentStmt.append(ch);
        } else if (ch == QLatin1Char(';') && !inString) {
            const QString trimmed = currentStmt.trimmed();
            currentStmt.clear();
            if (!trimmed.isEmpty()) {
                QSqlQuery q(db_);
                if (!q.exec(trimmed)) {
                    return StatusResult::err(
                        QString("Ошибка SQL: %1 (запрос: %2)")
                            .arg(q.lastError().text(), trimmed.left(120)));
                }
            }
        } else {
            currentStmt.append(ch);
        }
    }

    const QString tail = currentStmt.trimmed();
    if (!tail.isEmpty()) {
        QSqlQuery q(db_);
        if (!q.exec(tail)) {
            return StatusResult::err(q.lastError().text());
        }
    }
    return StatusResult::ok();
}

} // namespace Olkha
