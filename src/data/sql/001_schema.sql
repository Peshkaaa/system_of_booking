CREATE TABLE IF NOT EXISTS settings (
    key   TEXT PRIMARY KEY,
    value TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS zones (
    id         INTEGER PRIMARY KEY,
    name       TEXT NOT NULL UNIQUE,
    kind       TEXT NOT NULL CHECK (kind IN ('window', 'terrace', 'main_hall', 'bar', 'vip')),
    plan_x     REAL NOT NULL DEFAULT 0.0,
    plan_y     REAL NOT NULL DEFAULT 0.0,
    plan_w     REAL NOT NULL DEFAULT 1.0,
    plan_h     REAL NOT NULL DEFAULT 1.0,
    sort_order INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE IF NOT EXISTS dining_tables (
    id                INTEGER PRIMARY KEY,
    code              TEXT NOT NULL UNIQUE,
    zone_id           INTEGER NOT NULL REFERENCES zones(id),
    capacity          INTEGER NOT NULL CHECK (capacity > 0),
    grid_x            INTEGER NOT NULL DEFAULT 0,
    grid_y            INTEGER NOT NULL DEFAULT 0,
    plan_x            REAL NOT NULL DEFAULT 0.0,
    plan_y            REAL NOT NULL DEFAULT 0.0,
    shape             TEXT NOT NULL DEFAULT 'rect',
    has_outlet        INTEGER NOT NULL DEFAULT 0 CHECK (has_outlet IN (0, 1)),
    is_quiet          INTEGER NOT NULL DEFAULT 0 CHECK (is_quiet IN (0, 1)),
    has_sofa          INTEGER NOT NULL DEFAULT 0 CHECK (has_sofa IN (0, 1)),
    near_window       INTEGER NOT NULL DEFAULT 0 CHECK (near_window IN (0, 1)),
    min_deposit_minor INTEGER NOT NULL DEFAULT 0 CHECK (min_deposit_minor >= 0),
    description       TEXT NOT NULL DEFAULT ''
);

CREATE TABLE IF NOT EXISTS dish_categories (
    id         INTEGER PRIMARY KEY,
    name       TEXT NOT NULL UNIQUE,
    course     TEXT NOT NULL CHECK (course IN ('starter', 'soup', 'main', 'dessert', 'drink')),
    sort_order INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE IF NOT EXISTS dishes (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    category_id INTEGER NOT NULL REFERENCES dish_categories(id),
    name        TEXT NOT NULL,
    price_minor INTEGER NOT NULL CHECK (price_minor >= 0),
    weight_g    INTEGER NOT NULL DEFAULT 250 CHECK (weight_g > 0),
    kcal        INTEGER NOT NULL DEFAULT 300 CHECK (kcal >= 0),
    prep_min    INTEGER NOT NULL DEFAULT 15 CHECK (prep_min > 0),
    description TEXT NOT NULL DEFAULT '',
    is_active   INTEGER NOT NULL DEFAULT 1 CHECK (is_active IN (0, 1))
);

CREATE TABLE IF NOT EXISTS tags (
    id   INTEGER PRIMARY KEY AUTOINCREMENT,
    name TEXT NOT NULL UNIQUE
);

CREATE TABLE IF NOT EXISTS dish_tags (
    dish_id INTEGER NOT NULL REFERENCES dishes(id) ON DELETE CASCADE,
    tag_id  INTEGER NOT NULL REFERENCES tags(id) ON DELETE CASCADE,
    PRIMARY KEY (dish_id, tag_id)
);

CREATE TABLE IF NOT EXISTS guests (
    id    INTEGER PRIMARY KEY AUTOINCREMENT,
    name  TEXT NOT NULL,
    phone TEXT NOT NULL UNIQUE
);

CREATE TABLE IF NOT EXISTS occasions (
    id   INTEGER PRIMARY KEY AUTOINCREMENT,
    name TEXT NOT NULL UNIQUE
);

CREATE TABLE IF NOT EXISTS reservations (
    id               INTEGER PRIMARY KEY AUTOINCREMENT,
    booking_code     TEXT UNIQUE,
    guest_id         INTEGER NOT NULL REFERENCES guests(id),
    guest_name       TEXT NOT NULL,
    guest_phone      TEXT NOT NULL,
    table_id         INTEGER NOT NULL REFERENCES dining_tables(id),
    visit_date       TEXT NOT NULL,
    start_minutes    INTEGER NOT NULL CHECK (start_minutes >= 600 AND start_minutes < 1380),
    duration_minutes INTEGER NOT NULL CHECK (duration_minutes >= 30 AND duration_minutes <= 360),
    party_size       INTEGER NOT NULL CHECK (party_size >= 1),
    channel          TEXT NOT NULL CHECK (channel IN ('online', 'walk_in')),
    status           TEXT NOT NULL CHECK (status IN ('confirmed', 'seated', 'completed', 'cancelled')),
    occasion         TEXT NOT NULL DEFAULT 'Обычный визит',
    comment          TEXT NOT NULL DEFAULT '',
    created_at       TEXT NOT NULL DEFAULT (datetime('now', 'localtime'))
);

CREATE TABLE IF NOT EXISTS reservation_items (
    reservation_id   INTEGER NOT NULL REFERENCES reservations(id) ON DELETE CASCADE,
    dish_id          INTEGER NOT NULL REFERENCES dishes(id) ON DELETE RESTRICT,
    quantity         INTEGER NOT NULL DEFAULT 1 CHECK (quantity > 0),
    unit_price_minor INTEGER NOT NULL CHECK (unit_price_minor >= 0),
    PRIMARY KEY (reservation_id, dish_id)
);

CREATE TABLE IF NOT EXISTS reviews (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    author_name   TEXT NOT NULL,
    review_date   TEXT NOT NULL,
    rating        INTEGER NOT NULL CHECK (rating BETWEEN 1 AND 5),
    table_id      INTEGER REFERENCES dining_tables(id) ON DELETE SET NULL,
    dish_id       INTEGER REFERENCES dishes(id) ON DELETE SET NULL,
    comment       TEXT NOT NULL,
    manager_reply TEXT NOT NULL DEFAULT ''
);

CREATE TABLE IF NOT EXISTS waitlist (
    id                INTEGER PRIMARY KEY AUTOINCREMENT,
    guest_name        TEXT NOT NULL,
    guest_phone       TEXT NOT NULL,
    visit_date        TEXT NOT NULL,
    preferred_minutes INTEGER NOT NULL CHECK (preferred_minutes >= 600 AND preferred_minutes < 1380),
    party_size        INTEGER NOT NULL CHECK (party_size >= 1),
    comment           TEXT NOT NULL DEFAULT '',
    created_at        TEXT NOT NULL DEFAULT (datetime('now', 'localtime'))
);

CREATE INDEX IF NOT EXISTS ix_res_date_table ON reservations(visit_date, table_id, status);
CREATE INDEX IF NOT EXISTS ix_res_code       ON reservations(booking_code);
CREATE INDEX IF NOT EXISTS ix_res_items_res  ON reservation_items(reservation_id);
CREATE INDEX IF NOT EXISTS ix_reviews_table  ON reviews(table_id);
CREATE INDEX IF NOT EXISTS ix_reviews_dish   ON reviews(dish_id);
CREATE INDEX IF NOT EXISTS ix_waitlist_date  ON waitlist(visit_date, preferred_minutes);
