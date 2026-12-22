-- Aktifkan relasi foreign key dan mode Write-Ahead Logging (WAL)
PRAGMA foreign_keys = ON;
PRAGMA journal_mode = WAL;

-- 1. Tabel katalog barang
CREATE TABLE IF NOT EXISTS products (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    barcode     TEXT    NOT NULL UNIQUE,
    name        TEXT    NOT NULL,
    price       INTEGER NOT NULL CHECK (price >= 0),
    stock       INTEGER NOT NULL DEFAULT 0 CHECK (stock >= 0),
    updated_at  TEXT    NOT NULL DEFAULT (datetime('now', 'localtime'))
);

-- 2. Tabel header nota / transaksi penjualan
CREATE TABLE IF NOT EXISTS transactions (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    invoice_number  TEXT    NOT NULL UNIQUE,
    total_amount    INTEGER NOT NULL CHECK (total_amount >= 0),
    paid_amount     INTEGER NOT NULL CHECK (paid_amount >= total_amount),
    change_amount   INTEGER NOT NULL CHECK (change_amount >= 0),
    created_at      TEXT    NOT NULL DEFAULT (datetime('now', 'localtime'))
);

-- 3. Tabel rincian barang per nota
CREATE TABLE IF NOT EXISTS transaction_items (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    transaction_id  INTEGER NOT NULL,
    product_id      INTEGER,
    barcode_snap    TEXT    NOT NULL,
    name_snap       TEXT    NOT NULL,
    unit_price_snap INTEGER NOT NULL CHECK (unit_price_snap >= 0),
    quantity        INTEGER NOT NULL CHECK (quantity > 0),
    subtotal        INTEGER NOT NULL CHECK (subtotal >= 0),
    FOREIGN KEY (transaction_id) REFERENCES transactions(id) ON DELETE CASCADE,
    FOREIGN KEY (product_id) REFERENCES products(id) ON DELETE SET NULL
);

-- Index untuk mempercepat filter riwayat transaksi berdasarkan tanggal
CREATE INDEX IF NOT EXISTS idx_transactions_created_at
    ON transactions(created_at);