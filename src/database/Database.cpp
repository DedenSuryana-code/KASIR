#include "database/Database.hpp"

#include <sqlite3.h>

#include <stdexcept>
#include <utility>

namespace kasircore::database {

Database::Database(const std::string& dbPath) : path_(dbPath) {
    sqlite3* rawDb = nullptr;
    const int rc = sqlite3_open_v2(
        path_.c_str(),
        &rawDb,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
        nullptr
    );

    if (rc != SQLITE_OK) {
        const std::string errorMsg = (rawDb != nullptr)
            ? sqlite3_errmsg(rawDb)
            : "Gagal mengalokasikan memori untuk koneksi SQLite";
        if (rawDb != nullptr) {
            sqlite3_close(rawDb);
        }
        throw std::runtime_error("Gagal membuka database '" + path_ + "': " + errorMsg);
    }

    db_ = rawDb;

    try {
        // Pengaturan wajib di setiap koneksi baru
        execute("PRAGMA foreign_keys = ON;");
        execute("PRAGMA journal_mode = WAL;");
        execute("PRAGMA busy_timeout = 5000;");
    } catch (...) {
        // Destructor tidak otomatis jalan jika constructor melempar error,
        // jadi koneksi ditutup manual di sini agar tidak bocor
        sqlite3_close(db_);
        db_ = nullptr;
        throw;
    }
}

Database::~Database() {
    if (db_ != nullptr) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

Database::Database(Database&& other) noexcept
    : db_(std::exchange(other.db_, nullptr)),
      path_(std::move(other.path_)) {}

Database& Database::operator=(Database&& other) noexcept {
    if (this != &other) {
        if (db_ != nullptr) {
            sqlite3_close(db_);
        }
        db_ = std::exchange(other.db_, nullptr);
        path_ = std::move(other.path_);
    }
    return *this;
}

void Database::execute(const std::string& sql) {
    char* errMsg = nullptr;
    const int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errMsg);

    if (rc != SQLITE_OK) {
        const std::string message = (errMsg != nullptr)
            ? errMsg
            : sqlite3_errmsg(db_);
        if (errMsg != nullptr) {
            sqlite3_free(errMsg);
        }
        throw std::runtime_error("SQLite error: " + message);
    }
}

void Database::initializeSchema() {
    static constexpr const char* kSchemaSql = R"SQL(
        CREATE TABLE IF NOT EXISTS products (
            id          INTEGER PRIMARY KEY AUTOINCREMENT,
            barcode     TEXT    NOT NULL UNIQUE,
            name        TEXT    NOT NULL,
            price       INTEGER NOT NULL CHECK (price >= 0),
            stock       INTEGER NOT NULL DEFAULT 0 CHECK (stock >= 0),
            updated_at  TEXT    NOT NULL DEFAULT (datetime('now', 'localtime'))
        );

        CREATE TABLE IF NOT EXISTS transactions (
            id              INTEGER PRIMARY KEY AUTOINCREMENT,
            invoice_number  TEXT    NOT NULL UNIQUE,
            total_amount    INTEGER NOT NULL CHECK (total_amount >= 0),
            paid_amount     INTEGER NOT NULL CHECK (paid_amount >= total_amount),
            change_amount   INTEGER NOT NULL CHECK (change_amount >= 0),
            created_at      TEXT    NOT NULL DEFAULT (datetime('now', 'localtime'))
        );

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

        CREATE INDEX IF NOT EXISTS idx_transactions_created_at
            ON transactions(created_at);
    )SQL";

    execute(kSchemaSql);
}

} // namespace kasircore::database