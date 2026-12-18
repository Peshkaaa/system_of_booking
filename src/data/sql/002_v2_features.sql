-- Миграция v2: CRM гостей, Конструктор зала, Ночные смены, Персонал (PIN SHA-256) и Журнал аудита

-- 1. Расширяем таблицу гостей для CRM
ALTER TABLE guests ADD COLUMN phone_norm     TEXT NOT NULL DEFAULT '';
ALTER TABLE guests ADD COLUMN is_vip         INTEGER NOT NULL DEFAULT 0 CHECK (is_vip IN (0, 1));
ALTER TABLE guests ADD COLUMN is_blacklisted INTEGER NOT NULL DEFAULT 0 CHECK (is_blacklisted IN (0, 1));
ALTER TABLE guests ADD COLUMN no_show_count  INTEGER NOT NULL DEFAULT 0 CHECK (no_show_count >= 0);
ALTER TABLE guests ADD COLUMN notes          TEXT NOT NULL DEFAULT '';
ALTER TABLE guests ADD COLUMN created_at     TEXT NOT NULL DEFAULT '';

-- 2. Расширяем таблицу столов пропорциональными размерами и признаком активности
ALTER TABLE dining_tables ADD COLUMN width_ratio  REAL NOT NULL DEFAULT 0.18;
ALTER TABLE dining_tables ADD COLUMN height_ratio REAL NOT NULL DEFAULT 0.20;
ALTER TABLE dining_tables ADD COLUMN is_active    INTEGER NOT NULL DEFAULT 1 CHECK (is_active IN (0, 1));

-- Обновляем архитектурные координаты и пропорции по вместимости для базовых 12 столов
UPDATE dining_tables SET plan_x = 0.136, plan_y = 0.191, width_ratio = 0.132, height_ratio = 0.211 WHERE id = 1;
UPDATE dining_tables SET plan_x = 0.354, plan_y = 0.191, width_ratio = 0.132, height_ratio = 0.211 WHERE id = 2;
UPDATE dining_tables SET plan_x = 0.613, plan_y = 0.191, width_ratio = 0.171, height_ratio = 0.183 WHERE id = 3;
UPDATE dining_tables SET plan_x = 0.846, plan_y = 0.191, width_ratio = 0.202, height_ratio = 0.191 WHERE id = 4;
UPDATE dining_tables SET plan_x = 0.365, plan_y = 0.506, width_ratio = 0.171, height_ratio = 0.183 WHERE id = 5;
UPDATE dining_tables SET plan_x = 0.616, plan_y = 0.503, width_ratio = 0.138, height_ratio = 0.220 WHERE id = 6;
UPDATE dining_tables SET plan_x = 0.637, plan_y = 0.811, width_ratio = 0.186, height_ratio = 0.189 WHERE id = 7;
UPDATE dining_tables SET plan_x = 0.854, plan_y = 0.480, width_ratio = 0.141, height_ratio = 0.163 WHERE id = 8;
UPDATE dining_tables SET plan_x = 0.138, plan_y = 0.809, width_ratio = 0.180, height_ratio = 0.186 WHERE id = 9;
UPDATE dining_tables SET plan_x = 0.394, plan_y = 0.820, width_ratio = 0.213, height_ratio = 0.194 WHERE id = 10;
UPDATE dining_tables SET plan_x = 0.112, plan_y = 0.506, width_ratio = 0.166, height_ratio = 0.183 WHERE id = 11;
UPDATE dining_tables SET plan_x = 0.854, plan_y = 0.703, width_ratio = 0.141, height_ratio = 0.163 WHERE id = 12;

-- 3. Пересобираем reservations: nullable guest_id для анонимных walk-in и поддержка ночных смен (0..1800 мин)
CREATE TABLE reservations_v2 (
    id               INTEGER PRIMARY KEY AUTOINCREMENT,
    booking_code     TEXT UNIQUE,
    guest_id         INTEGER REFERENCES guests(id) ON DELETE SET NULL,
    guest_name       TEXT NOT NULL,
    guest_phone      TEXT NOT NULL,
    table_id         INTEGER NOT NULL REFERENCES dining_tables(id),
    visit_date       TEXT NOT NULL,
    start_minutes    INTEGER NOT NULL CHECK (start_minutes >= 0 AND start_minutes < 1800),
    duration_minutes INTEGER NOT NULL CHECK (duration_minutes >= 30 AND duration_minutes <= 360),
    party_size       INTEGER NOT NULL CHECK (party_size >= 1),
    channel          TEXT NOT NULL CHECK (channel IN ('online', 'walk_in')),
    status           TEXT NOT NULL CHECK (status IN ('confirmed', 'seated', 'completed', 'cancelled')),
    occasion         TEXT NOT NULL DEFAULT 'Обычный визит',
    comment          TEXT NOT NULL DEFAULT '',
    created_at       TEXT NOT NULL DEFAULT (datetime('now', 'localtime'))
);

INSERT INTO reservations_v2
    (id, booking_code, guest_id, guest_name, guest_phone, table_id, visit_date,
     start_minutes, duration_minutes, party_size, channel, status, occasion, comment, created_at)
SELECT
    id, booking_code, guest_id, guest_name, guest_phone, table_id, visit_date,
    start_minutes, duration_minutes, party_size, channel, status, occasion, comment, created_at
FROM reservations;

DROP TABLE reservations;
ALTER TABLE reservations_v2 RENAME TO reservations;

CREATE INDEX IF NOT EXISTS ix_res_date_table ON reservations(visit_date, table_id, status);
CREATE INDEX IF NOT EXISTS ix_res_code       ON reservations(booking_code);
CREATE INDEX IF NOT EXISTS ix_res_guest      ON reservations(guest_id);

-- 4. Пересобираем waitlist с поддержкой ночных смен (0..1800 мин)
CREATE TABLE waitlist_v2 (
    id                INTEGER PRIMARY KEY AUTOINCREMENT,
    guest_name        TEXT NOT NULL,
    guest_phone       TEXT NOT NULL,
    visit_date        TEXT NOT NULL,
    preferred_minutes INTEGER NOT NULL CHECK (preferred_minutes >= 0 AND preferred_minutes < 1800),
    party_size        INTEGER NOT NULL CHECK (party_size >= 1),
    comment           TEXT NOT NULL DEFAULT '',
    created_at        TEXT NOT NULL DEFAULT (datetime('now', 'localtime'))
);

INSERT INTO waitlist_v2
    (id, guest_name, guest_phone, visit_date, preferred_minutes, party_size, comment, created_at)
SELECT
    id, guest_name, guest_phone, visit_date, preferred_minutes, party_size, comment, created_at
FROM waitlist;

DROP TABLE waitlist;
ALTER TABLE waitlist_v2 RENAME TO waitlist;

CREATE INDEX IF NOT EXISTS ix_waitlist_date ON waitlist(visit_date, preferred_minutes);

-- 5. Сотрудники ресторана (аутентификация по PIN с солёным SHA-256)
CREATE TABLE IF NOT EXISTS staff_users (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    name       TEXT NOT NULL,
    role       TEXT NOT NULL CHECK (role IN ('hostess', 'manager')),
    pin_salt   TEXT NOT NULL,
    pin_hash   TEXT NOT NULL,
    is_active  INTEGER NOT NULL DEFAULT 1 CHECK (is_active IN (0, 1)),
    created_at TEXT NOT NULL DEFAULT (datetime('now', 'localtime'))
);

-- 6. Журнал аудита операций
CREATE TABLE IF NOT EXISTS audit_log (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    created_at  TEXT NOT NULL DEFAULT (datetime('now', 'localtime')),
    staff_name  TEXT NOT NULL,
    staff_role  TEXT NOT NULL,
    action      TEXT NOT NULL,
    entity_type TEXT NOT NULL,
    entity_id   TEXT NOT NULL DEFAULT '',
    details     TEXT NOT NULL DEFAULT ''
);

CREATE INDEX IF NOT EXISTS ix_audit_created ON audit_log(id DESC);
CREATE INDEX IF NOT EXISTS ix_guests_phone_norm ON guests(phone_norm);

-- 7. Параметры ресторана по умолчанию
INSERT OR IGNORE INTO settings (key, value) VALUES
    ('restaurant_name',     'Ольха'),
    ('restaurant_subtitle', 'Ресторан • Минск'),
    ('currency_code',       'BYN'),
    ('open_minutes',        '600'),
    ('close_minutes',       '1380'),
    ('slot_minutes',        '30'),
    ('online_discount_pct', '5'),
    ('avg_check_minor',     '4500');
